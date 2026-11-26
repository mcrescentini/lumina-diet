package watch

import (
	"context"
	"os"
	"path/filepath"
	"sync"
	"testing"
	"time"

	"dietlumina/go/config"
	"dietlumina/go/engine"
	"dietlumina/go/pipeline"
	"dietlumina/go/store"
)

func TestWatchFolderMode(t *testing.T) {
	sample, err := os.ReadFile(filepath.Join("..", "..", "core", "tests", "data", "sample.jpg"))
	if err != nil {
		t.Skip(err)
	}
	Quiet = 300 * time.Millisecond
	in, out := t.TempDir(), t.TempDir()
	st, err := store.Open(filepath.Join(t.TempDir(), "s.db"))
	if err != nil {
		t.Fatal(err)
	}
	defer st.Close()
	var mu sync.Mutex
	var done []pipeline.Event
	r := &Runner{
		Auto: config.Automation{ID: "a1", Folder: in, Recursive: true, Enabled: true, Photos: true,
			Options: engine.DefaultOptions(), Created: time.Now().Add(-time.Hour),
			Output: config.Output{Mode: config.OutputFolder, Folder: out, KeepStructure: true}},
		Store: st, Workers: 1,
		Emit: func(e pipeline.Event) {
			if e.Kind == pipeline.EventFileDone {
				mu.Lock()
				done = append(done, e)
				mu.Unlock()
			}
		},
	}
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	go r.Run(ctx)
	time.Sleep(200 * time.Millisecond)
	os.WriteFile(filepath.Join(in, "a.jpg"), sample, 0o644)
	os.MkdirAll(filepath.Join(in, "trip"), 0o755)
	time.Sleep(200 * time.Millisecond)
	os.WriteFile(filepath.Join(in, "trip", "b.jpg"), sample, 0o644)

	deadline := time.Now().Add(20 * time.Second)
	for time.Now().Before(deadline) {
		mu.Lock()
		n := len(done)
		mu.Unlock()
		if n >= 2 {
			break
		}
		time.Sleep(100 * time.Millisecond)
	}
	for _, rel := range []string{"a.jpg", "trip/b.jpg"} {
		if _, err := os.Stat(filepath.Join(out, rel)); err != nil {
			t.Fatalf("missing output %s (events %d)", rel, len(done))
		}
	}
	// No re-processing loop.
	time.Sleep(1500 * time.Millisecond)
	mu.Lock()
	defer mu.Unlock()
	if len(done) != 2 {
		t.Fatalf("expected 2 events, got %d", len(done))
	}
}
