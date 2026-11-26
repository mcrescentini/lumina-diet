// Package watch runs automation rules: it watches folders and optimizes new or
// changed files once they are stable (fully written).
package watch

import (
	"context"
	"log"
	"os"
	"path/filepath"
	"strings"
	"sync"
	"time"

	"github.com/fsnotify/fsnotify"

	"dietlumina/go/config"
	"dietlumina/go/fsutil"
	"dietlumina/go/pipeline"
	"dietlumina/go/store"
)

// Quiet is how long a file must stay unchanged before it is processed.
var Quiet = 3 * time.Second

// Runner watches one automation folder.
type Runner struct {
	Auto    config.Automation
	Store   *store.Store
	Video   pipeline.VideoProcessor
	Workers int
	Emit    func(pipeline.Event)
	Paused  func() bool

	mu      sync.Mutex
	pending map[string]time.Time
	w       *fsnotify.Watcher
}

func (r *Runner) plan(paths []string) pipeline.Plan {
	a := r.Auto
	return pipeline.Plan{
		Inputs: paths, Recursive: false, Options: a.Options, Output: a.Output, Workers: r.Workers,
		Photos: a.Photos, Heic: a.Heic, Videos: a.Videos && r.Video != nil, Video: r.Video, Source: a.ID, Root: a.Folder,
	}
}

// ignore filters our own outputs and temporary files.
func (r *Runner) ignore(path string) bool {
	if fsutil.IsTemp(path) || fsutil.IsHidden(path) {
		return true
	}
	o := r.Auto.Output
	if o.Mode == config.OutputSuffix && o.Suffix != "" {
		stem := strings.TrimSuffix(filepath.Base(path), filepath.Ext(path))
		if strings.HasSuffix(stem, o.Suffix) {
			return true
		}
	}
	if o.Mode == config.OutputFolder && o.Folder != "" {
		if rel, err := filepath.Rel(o.Folder, path); err == nil && !strings.HasPrefix(rel, "..") {
			return true
		}
	}
	return false
}

func (r *Runner) addTree(root string) {
	_ = filepath.WalkDir(root, func(p string, d os.DirEntry, err error) error {
		if err != nil || !d.IsDir() {
			return nil
		}
		if p != root && (!r.Auto.Recursive || fsutil.IsHidden(p) || r.ignore(p)) {
			return filepath.SkipDir
		}
		if err := r.w.Add(p); err != nil {
			log.Printf("watch %s: %v", p, err)
		}
		return nil
	})
}

// Run blocks until ctx is cancelled.
func (r *Runner) Run(ctx context.Context) error {
	w, err := fsnotify.NewWatcher()
	if err != nil {
		return err
	}
	defer w.Close()
	r.w = w
	r.pending = map[string]time.Time{}
	r.addTree(r.Auto.Folder)
	r.initialScan()

	tick := time.NewTicker(time.Second)
	defer tick.Stop()
	for {
		select {
		case <-ctx.Done():
			return nil
		case ev, ok := <-w.Events:
			if !ok {
				return nil
			}
			if ev.Op&(fsnotify.Create|fsnotify.Write|fsnotify.Rename) == 0 || r.ignore(ev.Name) {
				continue
			}
			fi, err := os.Stat(ev.Name)
			if err != nil {
				continue
			}
			if fi.IsDir() {
				if r.Auto.Recursive && ev.Op&fsnotify.Create != 0 {
					r.addTree(ev.Name)
					r.scanDir(ev.Name) // files copied together with the folder
				}
				continue
			}
			r.mu.Lock()
			r.pending[ev.Name] = time.Now()
			r.mu.Unlock()
		case err := <-w.Errors:
			log.Printf("watcher: %v", err)
		case <-tick.C:
			if r.Paused != nil && r.Paused() {
				continue
			}
			r.flush(ctx)
		}
	}
}

// initialScan queues files changed after the rule was created that we have not seen.
func (r *Runner) initialScan() {
	_ = filepath.WalkDir(r.Auto.Folder, func(p string, d os.DirEntry, err error) error {
		if err != nil {
			return nil
		}
		if d.IsDir() {
			if p != r.Auto.Folder && (!r.Auto.Recursive || fsutil.IsHidden(p) || r.ignore(p)) {
				return filepath.SkipDir
			}
			return nil
		}
		if r.ignore(p) {
			return nil
		}
		fi, err := d.Info()
		if err != nil || fi.ModTime().Before(r.Auto.Created) {
			return nil
		}
		if _, seen := r.Store.Get(p); !seen {
			r.pending[p] = time.Time{}
		}
		return nil
	})
}

func (r *Runner) scanDir(dir string) {
	entries, _ := os.ReadDir(dir)
	r.mu.Lock()
	defer r.mu.Unlock()
	for _, e := range entries {
		p := filepath.Join(dir, e.Name())
		if !e.IsDir() && !r.ignore(p) {
			r.pending[p] = time.Now()
		}
	}
}

func (r *Runner) flush(ctx context.Context) {
	now := time.Now()
	var ready []string
	r.mu.Lock()
	for p, t := range r.pending {
		if now.Sub(t) < Quiet {
			continue
		}
		delete(r.pending, p)
		fi, err := os.Stat(p)
		if err != nil || !fi.Mode().IsRegular() {
			continue
		}
		if now.Sub(fi.ModTime()) < Quiet { // still being written
			r.pending[p] = now
			continue
		}
		if r.Store.Unchanged(p, fi) {
			continue
		}
		ready = append(ready, p)
	}
	r.mu.Unlock()
	if len(ready) == 0 {
		return
	}
	p := r.plan(ready)
	items, _ := pipeline.Scan(ctx, p)
	if len(items) == 0 {
		return
	}
	pipeline.Run(ctx, p, items, r.Store, r.Emit)
}
