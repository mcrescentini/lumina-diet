// Command dlumina is the Diet Lumina command-line tool.
//
//	dlumina optimize [flags] <files or folders...>
//	dlumina convert  [flags] <files or folders...>   (HEIC -> JPG only)
//	dlumina compare  <original> <candidate>
//	dlumina stats
//	dlumina version
package main

import (
	"context"
	"encoding/json"
	"errors"
	"flag"
	"fmt"
	"os"
	"os/signal"
	"strconv"
	"strings"
	"sync"
	"syscall"
	"time"

	"dietlumina/go/config"
	"dietlumina/go/engine"
	"dietlumina/go/fsutil"
	"dietlumina/go/pipeline"
	"dietlumina/go/store"
	"dietlumina/go/video"
)

const appVersion = "0.9.0"

// Exit codes.
const (
	exitOK      = 0
	exitPartial = 1
	exitFatal   = 2
	exitCancel  = 130
)

func main() {
	if len(os.Args) < 2 {
		usage()
		os.Exit(exitFatal)
	}
	switch os.Args[1] {
	case "optimize":
		os.Exit(runBatch(os.Args[2:], false))
	case "convert":
		os.Exit(runBatch(os.Args[2:], true))
	case "compare":
		os.Exit(runCompare(os.Args[2:]))
	case "stats":
		os.Exit(runStats())
	case "version", "--version", "-v":
		fmt.Printf("dlumina %s (engine %s)\n", appVersion, engine.Version())
	case "help", "-h", "--help":
		usage()
	default:
		fmt.Fprintf(os.Stderr, "unknown command %q\n\n", os.Args[1])
		usage()
		os.Exit(exitFatal)
	}
}

func usage() {
	fmt.Fprint(os.Stderr, `Diet Lumina — lighter photos and videos, same look.

Usage:
  dlumina optimize [flags] <files or folders...>
  dlumina convert  [flags] <files or folders...>    convert HEIC to optimized JPG
  dlumina compare  <original> <candidate>           SSIMULACRA2 score (100 = identical)
  dlumina stats                                      cumulative savings
  dlumina version

Run "dlumina optimize -h" for flags.
`)
}

type batchFlags struct {
	level, out, suffix, conflict, resize, progressive, metadata string
	replace, noStructure, noSkip, force, srgb, json, dryRun      bool
	noRecursive, videos, heic, photos, allowSecondary            bool
	jobs                                                         int
	minSaving                                                    float64
}

func parseLevel(s string) (engine.Level, error) {
	switch strings.ToLower(s) {
	case "max", "massima", "0":
		return engine.LevelMax, nil
	case "high", "alta", "1", "":
		return engine.LevelHigh, nil
	case "medium", "media", "2":
		return engine.LevelMedium, nil
	}
	return 0, fmt.Errorf("invalid level %q (max|high|medium)", s)
}

// parseResize accepts "50%", "2048" (long edge), "1920x1080" (box), "12mp".
func parseResize(s string, o *engine.Options) error {
	s = strings.ToLower(strings.TrimSpace(s))
	if s == "" {
		return nil
	}
	switch {
	case strings.HasSuffix(s, "%"):
		v, err := strconv.Atoi(strings.TrimSuffix(s, "%"))
		if err != nil || v < 1 || v > 99 {
			return fmt.Errorf("invalid resize %q", s)
		}
		o.ResizeMode, o.ResizeA = engine.ResizePercent, uint32(v)
	case strings.HasSuffix(s, "mp"):
		v, err := strconv.ParseFloat(strings.TrimSuffix(s, "mp"), 64)
		if err != nil || v <= 0 {
			return fmt.Errorf("invalid resize %q", s)
		}
		o.ResizeMode, o.ResizeA = engine.ResizeMegapixels, uint32(v*100)
	case strings.Contains(s, "x"):
		parts := strings.SplitN(s, "x", 2)
		w, err1 := strconv.Atoi(parts[0])
		h, err2 := strconv.Atoi(parts[1])
		if err1 != nil || err2 != nil || w < 1 || h < 1 {
			return fmt.Errorf("invalid resize %q", s)
		}
		o.ResizeMode, o.ResizeA, o.ResizeB = engine.ResizeBox, uint32(w), uint32(h)
	default:
		v, err := strconv.Atoi(s)
		if err != nil || v < 16 {
			return fmt.Errorf("invalid resize %q", s)
		}
		o.ResizeMode, o.ResizeA = engine.ResizeLongEdge, uint32(v)
	}
	return nil
}

func runBatch(args []string, convertOnly bool) int {
	name := "optimize"
	if convertOnly {
		name = "convert"
	}
	fs := flag.NewFlagSet(name, flag.ContinueOnError)
	var f batchFlags
	fs.StringVar(&f.level, "level", "high", "quality level: max | high | medium")
	fs.StringVar(&f.out, "out", "", "write results to this folder (default when no --replace/--suffix)")
	fs.BoolVar(&f.replace, "replace", false, "replace originals (originals go to the Trash)")
	fs.StringVar(&f.suffix, "suffix", "", "write next to the original with this suffix (e.g. _dl)")
	fs.BoolVar(&f.noStructure, "flat", false, "do not recreate sub-folders in --out")
	fs.StringVar(&f.conflict, "conflict", "rename", "when the destination exists: rename | overwrite | skip")
	fs.StringVar(&f.resize, "resize", "", `resize: "50%", "2048" (long edge), "1920x1080", "12mp"`)
	fs.StringVar(&f.metadata, "metadata", "keep", "metadata: keep | strip-gps | strip")
	fs.StringVar(&f.progressive, "progressive", "keep", "progressive JPEG: keep | never | always")
	fs.BoolVar(&f.srgb, "srgb", false, "convert wide-gamut images to sRGB")
	fs.BoolVar(&f.noSkip, "no-skip", false, "also process JPEGs that are already heavily compressed")
	fs.BoolVar(&f.force, "force", false, "re-process files already optimized by Diet Lumina")
	fs.BoolVar(&f.allowSecondary, "allow-secondary", false, "process files with HDR gain maps / depth (they are dropped)")
	fs.Float64Var(&f.minSaving, "min-saving", 5, "minimum saving in percent, otherwise keep the original")
	fs.IntVar(&f.jobs, "jobs", 0, "parallel workers (0 = auto)")
	fs.BoolVar(&f.noRecursive, "no-recursive", false, "do not descend into sub-folders")
	fs.BoolVar(&f.videos, "videos", false, "also optimize MP4/MOV videos (needs ffmpeg)")
	fs.BoolVar(&f.json, "json", false, "print one JSON object per file and a final summary")
	fs.BoolVar(&f.dryRun, "dry-run", false, "list what would be processed and exit")
	if err := fs.Parse(args); err != nil {
		return exitFatal
	}
	inputs := fs.Args()
	if len(inputs) == 0 {
		fmt.Fprintln(os.Stderr, "no input files or folders")
		return exitFatal
	}

	opts := engine.DefaultOptions()
	var err error
	if opts.Level, err = parseLevel(f.level); err != nil {
		return fatal(err)
	}
	if err := parseResize(f.resize, &opts); err != nil {
		return fatal(err)
	}
	switch f.metadata {
	case "keep":
	case "strip-gps":
		opts.Metadata = engine.MetadataStripGPS
	case "strip":
		opts.Metadata = engine.MetadataStripAll
	default:
		return fatal(fmt.Errorf("invalid --metadata %q", f.metadata))
	}
	switch f.progressive {
	case "keep":
	case "never":
		opts.Progressive = engine.ProgressiveNever
	case "always":
		opts.Progressive = engine.ProgressiveAlways
	default:
		return fatal(fmt.Errorf("invalid --progressive %q", f.progressive))
	}
	if f.srgb {
		opts.Color = engine.ColorSRGB
	}
	opts.SkipLowQuality = !f.noSkip
	opts.Force = f.force
	opts.AllowSecondary = f.allowSecondary
	opts.MinSaving = float32(f.minSaving / 100)

	out := config.Output{KeepStructure: !f.noStructure, JpegExt: ".jpg", HeicOriginal: "keep"}
	switch f.conflict {
	case "rename":
		out.Conflict = int(fsutil.ConflictRename)
	case "overwrite":
		out.Conflict = int(fsutil.ConflictOverwrite)
	case "skip":
		out.Conflict = int(fsutil.ConflictSkip)
	default:
		return fatal(fmt.Errorf("invalid --conflict %q", f.conflict))
	}
	modes := 0
	for _, b := range []bool{f.replace, f.suffix != "", f.out != ""} {
		if b {
			modes++
		}
	}
	switch {
	case modes > 1:
		return fatal(errors.New("use only one of --out, --replace, --suffix"))
	case f.replace:
		out.Mode = config.OutputReplace
	case f.suffix != "":
		out.Mode, out.Suffix = config.OutputSuffix, f.suffix
	case f.out != "":
		out.Mode, out.Folder = config.OutputFolder, f.out
	default:
		return fatal(errors.New("choose where to write: --out DIR, --suffix _dl or --replace"))
	}

	plan := pipeline.Plan{
		Inputs: inputs, Recursive: !f.noRecursive, Options: opts, Output: out, Workers: f.jobs,
		Photos: !convertOnly, Heic: true, Videos: f.videos && !convertOnly, Source: "cli", CopySkipped: true,
	}
	if plan.Videos {
		vp, err := video.New("")
		if err != nil {
			return fatal(err)
		}
		plan.Video = vp
	}

	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer stop()
	items, err := pipeline.Scan(ctx, plan)
	if err != nil && ctx.Err() == nil {
		return fatal(err)
	}
	if len(items) == 0 {
		fmt.Fprintln(os.Stderr, "nothing to process")
		return exitOK
	}
	if f.dryRun {
		for _, it := range items {
			d, _ := pipeline.Destination(it, out)
			fmt.Printf("%s -> %s\n", it.Path, d)
		}
		return exitOK
	}

	st, _ := store.Open(config.Path("state-app.db")) // optional: absent when the app holds it
	defer st.Close()

	var mu sync.Mutex
	enc := json.NewEncoder(os.Stdout)
	sum := pipeline.Run(ctx, plan, items, st, func(e pipeline.Event) {
		mu.Lock()
		defer mu.Unlock()
		switch e.Kind {
		case pipeline.EventFileDone:
			if f.json {
				enc.Encode(e)
				return
			}
			printEvent(e)
		case pipeline.EventFinished:
			if f.json {
				enc.Encode(map[string]any{"summary": e.Summary})
			}
		}
	})
	if !f.json {
		fmt.Printf("\n%d files: %d optimized, %d skipped, %d failed — %s → %s (saved %s, %.1f%%) in %s\n",
			sum.Total, sum.OK, sum.Skipped, sum.Failed, pipeline.HumanBytes(sum.BytesIn),
			pipeline.HumanBytes(sum.BytesOut), pipeline.HumanBytes(sum.BytesIn-sum.BytesOut),
			pct(sum.BytesIn, sum.BytesOut), sum.Elapsed.Round(time.Millisecond))
	}
	switch {
	case sum.Canceled:
		return exitCancel
	case sum.Failed > 0:
		return exitPartial
	}
	return exitOK
}

func pct(in, out int64) float64 {
	if in == 0 {
		return 0
	}
	return 100 * (1 - float64(out)/float64(in))
}

func printEvent(e pipeline.Event) {
	r := e.Result
	prefix := fmt.Sprintf("[%d/%d]", e.Index, e.Total)
	switch r.Status {
	case engine.StatusOK:
		fmt.Printf("%s ✓ %s  %s → %s (-%.1f%%)\n", prefix, e.Item.Path, pipeline.HumanBytes(r.InBytes),
			pipeline.HumanBytes(r.OutBytes), pct(r.InBytes, r.OutBytes))
	case engine.StatusSkipped:
		fmt.Printf("%s – %s  skipped: %s\n", prefix, e.Item.Path, r.Message)
	default:
		fmt.Printf("%s ✗ %s  %s: %s\n", prefix, e.Item.Path, r.Status, r.Message)
	}
}

func runCompare(args []string) int {
	if len(args) != 2 {
		return fatal(errors.New("usage: dlumina compare <original> <candidate>"))
	}
	a, err := os.ReadFile(args[0])
	if err != nil {
		return fatal(err)
	}
	b, err := os.ReadFile(args[1])
	if err != nil {
		return fatal(err)
	}
	s, err := engine.Compare(a, b)
	if err != nil {
		return fatal(err)
	}
	fmt.Printf("%.2f\n", s)
	return exitOK
}

func runStats() int {
	st, err := store.Open(config.Path("state-app.db"))
	if err != nil {
		return fatal(fmt.Errorf("cannot open statistics (is the app running?): %w", err))
	}
	defer st.Close()
	t := st.Totals()
	fmt.Printf("Optimized: %d files, skipped %d, failed %d\nSaved: %s (%s → %s, %.1f%%)\n",
		t.Files, t.Skipped, t.Failed, pipeline.HumanBytes(t.Saved()), pipeline.HumanBytes(t.BytesIn),
		pipeline.HumanBytes(t.BytesOut), pct(t.BytesIn, t.BytesOut))
	return exitOK
}

func fatal(err error) int {
	fmt.Fprintln(os.Stderr, "error:", err)
	return exitFatal
}
