// Package pipeline scans inputs, schedules optimization jobs on a worker pool and
// writes results safely (temp file + atomic rename, originals to the Trash).
package pipeline

import (
	"context"
	"errors"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"sync"
	"time"

	"dietlumina/go/config"
	"dietlumina/go/engine"
	"dietlumina/go/fsutil"
	"dietlumina/go/i18n"
	"dietlumina/go/store"
)

// Kind of media.
type Kind int

const (
	KindImage Kind = iota
	KindVideo
)

// Item is one file to process.
type Item struct {
	Path   string        `json:"path"`
	Root   string        `json:"root"` // input root (for keep-structure)
	Kind   Kind          `json:"kind"`
	Format engine.Format `json:"format"`
	Size   int64         `json:"size"`
}

// VideoResult is returned by a VideoProcessor.
type VideoResult struct {
	Status   engine.Status
	Skip     engine.SkipReason
	InBytes  int64
	OutBytes int64
	Score    float32
	Message  string
}

// VideoProcessor optimizes a video file into dst (a temporary path).
type VideoProcessor interface {
	Optimize(ctx context.Context, src, dst string, level engine.Level, progress func(float64)) (VideoResult, error)
}

// Plan describes a batch.
type Plan struct {
	Inputs    []string
	Recursive bool
	Options   engine.Options
	Output    config.Output
	Workers   int
	Photos    bool // JPEG
	Heic      bool
	Videos    bool
	Source    string // "app", "cli", automation id
	// Root overrides the structure root for single-file inputs (watched folders).
	Root  string
	Video VideoProcessor
	// CopySkipped copies unchanged originals into the output folder (folder mode),
	// so the export folder is complete.
	CopySkipped bool
}

// EventKind of a progress event.
type EventKind int

const (
	EventStarted EventKind = iota
	EventFileDone
	EventProgress // video progress
	EventFinished
)

// Event reports progress.
type Event struct {
	Kind     EventKind     `json:"kind"`
	Item     Item          `json:"item"`
	Dst      string        `json:"dst,omitempty"`
	Result   engine.Result `json:"result"`
	Err      string        `json:"err,omitempty"`
	Index    int           `json:"index"`
	Total    int           `json:"total"`
	Fraction float64       `json:"fraction,omitempty"`
	Summary  *Summary      `json:"summary,omitempty"`
}

// Summary of a batch.
type Summary struct {
	Total    int           `json:"total"`
	OK       int           `json:"ok"`
	Skipped  int           `json:"skipped"`
	Failed   int           `json:"failed"`
	BytesIn  int64         `json:"bytesIn"`
	BytesOut int64         `json:"bytesOut"`
	Elapsed  time.Duration `json:"elapsed"`
	Canceled bool          `json:"canceled"`
}

// DefaultWorkers balances CPU use and memory (a 24 MP photo peaks at ~600 MB).
func DefaultWorkers() int {
	n := runtime.NumCPU() / 2
	if n < 1 {
		n = 1
	}
	if n > 6 {
		n = 6
	}
	return n
}

var videoExts = map[string]bool{".mp4": true, ".mov": true, ".m4v": true}

// Classify inspects a file and returns its kind/format, or ok=false if unsupported.
func Classify(path string) (Kind, engine.Format, bool) {
	f, err := os.Open(path)
	if err != nil {
		return 0, 0, false
	}
	defer f.Close()
	head := make([]byte, 64)
	n, _ := io.ReadFull(f, head)
	head = head[:n]
	switch engine.DetectFormat(head) {
	case engine.FormatJPEG:
		return KindImage, engine.FormatJPEG, true
	case engine.FormatHEIC:
		return KindImage, engine.FormatHEIC, true
	}
	if videoExts[strings.ToLower(filepath.Ext(path))] && len(head) >= 12 && string(head[4:8]) == "ftyp" {
		return KindVideo, engine.FormatUnknown, true
	}
	return 0, 0, false
}

// Scan expands inputs into items according to the plan's type filters.
func Scan(ctx context.Context, p Plan) ([]Item, error) {
	var items []Item
	seen := map[string]bool{}
	outAbs := ""
	if p.Output.Mode == config.OutputFolder && p.Output.Folder != "" {
		outAbs, _ = filepath.Abs(p.Output.Folder)
	}
	add := func(path, root string) {
		abs, err := filepath.Abs(path)
		if err != nil || seen[abs] || fsutil.IsTemp(abs) || fsutil.IsHidden(abs) {
			return
		}
		kind, format, ok := Classify(abs)
		if !ok {
			return
		}
		if (format == engine.FormatJPEG && !p.Photos) || (format == engine.FormatHEIC && !p.Heic) ||
			(kind == KindVideo && (!p.Videos || p.Video == nil)) {
			return
		}
		fi, err := os.Stat(abs)
		if err != nil || !fi.Mode().IsRegular() {
			return
		}
		seen[abs] = true
		if p.Root != "" {
			root = p.Root
		}
		items = append(items, Item{Path: abs, Root: root, Kind: kind, Format: format, Size: fi.Size()})
	}
	for _, in := range p.Inputs {
		if ctx.Err() != nil {
			return items, ctx.Err()
		}
		fi, err := os.Stat(in)
		if err != nil {
			continue
		}
		if !fi.IsDir() {
			add(in, filepath.Dir(in))
			continue
		}
		root, _ := filepath.Abs(in)
		err = filepath.WalkDir(root, func(path string, d fs.DirEntry, err error) error {
			if err != nil {
				return nil // unreadable entry: skip
			}
			if ctx.Err() != nil {
				return ctx.Err()
			}
			if d.IsDir() {
				if path != root && (!p.Recursive || fsutil.IsHidden(path)) {
					return filepath.SkipDir
				}
				if outAbs != "" && path != root && path == outAbs {
					return filepath.SkipDir // never re-process our own output
				}
				return nil
			}
			if d.Type()&fs.ModeSymlink != 0 {
				return nil
			}
			add(path, root)
			return nil
		})
		if err != nil && !errors.Is(err, context.Canceled) {
			return items, err
		}
	}
	return items, nil
}

// Destination computes where the result for item goes.
func Destination(it Item, out config.Output) (dst string, inPlace bool) {
	dir := filepath.Dir(it.Path)
	base := filepath.Base(it.Path)
	ext := filepath.Ext(base)
	stem := strings.TrimSuffix(base, ext)
	if it.Format == engine.FormatHEIC {
		ext = out.JpegExt
		if ext == "" {
			ext = ".jpg"
		}
	}
	switch out.Mode {
	case config.OutputReplace:
		if it.Format == engine.FormatHEIC {
			return filepath.Join(dir, stem+ext), false
		}
		return it.Path, true
	case config.OutputSuffix:
		return filepath.Join(dir, stem+out.Suffix+ext), false
	default: // folder
		target := out.Folder
		if out.KeepStructure && it.Root != "" {
			if rel, err := filepath.Rel(it.Root, dir); err == nil && !strings.HasPrefix(rel, "..") {
				target = filepath.Join(target, rel)
			}
		}
		return filepath.Join(target, stem+ext), false
	}
}

// Run processes items with a worker pool. emit may be nil; it is called from
// worker goroutines (must be safe for concurrent use).
func Run(ctx context.Context, p Plan, items []Item, st *store.Store, emit func(Event)) Summary {
	start := time.Now()
	if emit == nil {
		emit = func(Event) {}
	}
	workers := p.Workers
	if workers <= 0 {
		workers = DefaultWorkers()
	}
	if workers > len(items) {
		workers = len(items)
	}
	sum := Summary{Total: len(items)}
	emit(Event{Kind: EventStarted, Total: len(items)})
	var mu sync.Mutex
	var done int
	jobs := make(chan int)
	var wg sync.WaitGroup
	for w := 0; w < workers; w++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			eng, err := engine.New()
			if err != nil {
				return
			}
			defer eng.Close()
			for i := range jobs {
				it := items[i]
				ev := process(ctx, eng, p, it, st, func(f float64) {
					emit(Event{Kind: EventProgress, Item: it, Fraction: f, Total: len(items)})
				})
				mu.Lock()
				done++
				ev.Index = done
				ev.Total = len(items)
				switch ev.Result.Status {
				case engine.StatusOK:
					sum.OK++
					sum.BytesIn += ev.Result.InBytes
					sum.BytesOut += ev.Result.OutBytes
				case engine.StatusSkipped:
					sum.Skipped++
				case engine.StatusCancelled:
				default:
					sum.Failed++
				}
				mu.Unlock()
				emit(ev)
			}
		}()
	}
loop:
	for i := range items {
		select {
		case <-ctx.Done():
			break loop
		case jobs <- i:
		}
	}
	close(jobs)
	wg.Wait()
	sum.Elapsed = time.Since(start)
	sum.Canceled = ctx.Err() != nil
	emit(Event{Kind: EventFinished, Total: len(items), Summary: &sum})
	return sum
}

func process(ctx context.Context, eng *engine.Engine, p Plan, it Item, st *store.Store, progress func(float64)) Event {
	ev := Event{Kind: EventFileDone, Item: it}
	fail := func(status engine.Status, err error) Event {
		ev.Result.Status = status
		ev.Result.InBytes = it.Size
		ev.Err = err.Error()
		ev.Result.Message = err.Error()
		record(st, p, it, nil, ev)
		return ev
	}
	fi, err := os.Stat(it.Path)
	if err != nil {
		return fail(engine.StatusIO, err)
	}
	dst, inPlace := Destination(it, p.Output)
	if err := os.MkdirAll(filepath.Dir(dst), 0o755); err != nil {
		return fail(engine.StatusIO, err)
	}
	var tmp string
	switch it.Kind {
	case KindImage:
		data, err := os.ReadFile(it.Path)
		if err != nil {
			return fail(engine.StatusIO, err)
		}
		out, res, err := eng.Optimize(ctx, data, p.Options)
		ev.Result = res
		if err != nil {
			return fail(engine.StatusInternal, err)
		}
		if res.Status != engine.StatusOK {
			if res.Status == engine.StatusSkipped && p.CopySkipped && !inPlace && p.Output.Mode == config.OutputFolder &&
				it.Format == engine.FormatJPEG {
				if d, err := copySkipped(it.Path, dst, fi, p.Output); err == nil {
					ev.Dst = d
				}
			}
			record(st, p, it, fi, ev)
			return ev
		}
		tmp, err = fsutil.WriteTemp(filepath.Dir(dst), out, fi.Mode())
		if err != nil {
			return fail(engine.StatusIO, err)
		}
	case KindVideo:
		f, err := os.CreateTemp(filepath.Dir(dst), fsutil.TempPrefix+"*"+filepath.Ext(dst))
		if err != nil {
			return fail(engine.StatusIO, err)
		}
		tmp = f.Name()
		f.Close()
		vr, err := p.Video.Optimize(ctx, it.Path, tmp, p.Options.Level, progress)
		ev.Result = engine.Result{Status: vr.Status, SkipReason: vr.Skip, InBytes: vr.InBytes, OutBytes: vr.OutBytes,
			Score: vr.Score, Message: vr.Message}
		if err != nil || vr.Status != engine.StatusOK {
			os.Remove(tmp)
			if err != nil {
				return fail(engine.StatusInternal, err)
			}
			if vr.Status == engine.StatusSkipped && p.CopySkipped && p.Output.Mode == config.OutputFolder {
				if d, err := copySkipped(it.Path, dst, fi, p.Output); err == nil {
					ev.Dst = d
				}
			}
			record(st, p, it, fi, ev)
			return ev
		}
	}
	_ = fsutil.CopyTimes(fi, tmp)

	// Commit.
	if inPlace {
		if err := fsutil.Commit(tmp, dst, true); err != nil {
			os.Remove(tmp)
			return fail(engine.StatusIO, err)
		}
	} else {
		policy := fsutil.ConflictPolicy(p.Output.Conflict)
		final, err := fsutil.ResolveConflict(dst, policy)
		if err != nil {
			os.Remove(tmp)
			ev.Result.Status = engine.StatusSkipped
			ev.Result.Message = "destination exists"
			record(st, p, it, fi, ev)
			return ev
		}
		if err := fsutil.Commit(tmp, final, policy == fsutil.ConflictOverwrite); err != nil {
			os.Remove(tmp)
			return fail(engine.StatusIO, err)
		}
		dst = final
		if it.Format == engine.FormatHEIC && p.Output.Mode == config.OutputReplace && p.Output.HeicOriginal == "trash" {
			_ = fsutil.MoveToTrash(it.Path)
		}
	}
	ev.Dst = dst
	if nfi, err := os.Stat(dst); err == nil && inPlace {
		fi = nfi // remember the new file so watchers don't re-process it
	}
	record(st, p, it, fi, ev)
	return ev
}

func copySkipped(src, dst string, fi os.FileInfo, out config.Output) (string, error) {
	final, err := fsutil.ResolveConflict(dst, fsutil.ConflictPolicy(out.Conflict))
	if err != nil {
		return "", err
	}
	data, err := os.ReadFile(src)
	if err != nil {
		return "", err
	}
	tmp, err := fsutil.WriteTemp(filepath.Dir(final), data, fi.Mode())
	if err != nil {
		return "", err
	}
	_ = fsutil.CopyTimes(fi, tmp)
	if err := fsutil.Commit(tmp, final, false); err != nil {
		os.Remove(tmp)
		return "", err
	}
	return final, nil
}

func record(st *store.Store, p Plan, it Item, fi os.FileInfo, ev Event) {
	if st == nil {
		return
	}
	out := ev.Result.OutBytes
	if ev.Result.Status != engine.StatusOK {
		out = ev.Result.InBytes
	}
	_ = st.Record(it.Path, fi, store.LogEntry{
		Source: p.Source, Path: it.Path, Dst: ev.Dst, Status: int(ev.Result.Status), Skip: int(ev.Result.SkipReason),
		BytesIn: ev.Result.InBytes, BytesOut: out, Message: ev.Result.Message,
	}, int(p.Options.Level))
}

// HumanBytes formats a byte count.
func HumanBytes(n int64) string {
	const unit = 1024
	if n < unit {
		return fmt.Sprintf("%d B", n)
	}
	div, exp := int64(unit), 0
	for m := n / unit; m >= unit; m /= unit {
		div *= unit
		exp++
	}
	return fmt.Sprintf("%.1f %cB", float64(n)/float64(div), "KMGTPE"[exp])
}

// SummaryLine is a short human-readable summary in English (used by the CLI).
func SummaryLine(s Summary) string { return LocalSummary(s, "en") }

// LocalSummary is SummaryLine in the given language ("it", "en"), for notifications.
func LocalSummary(s Summary, lang string) string {
	saved := s.BytesIn - s.BytesOut
	pct := 0.0
	if s.BytesIn > 0 {
		pct = 100 * float64(saved) / float64(s.BytesIn)
	}
	return i18n.T(lang, "summary", s.OK, s.Skipped, s.Failed, HumanBytes(saved), pct)
}
