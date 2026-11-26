package pipeline

import (
	"context"
	"os"
	"path/filepath"
	"sync"
	"testing"

	"dietlumina/go/config"
	"dietlumina/go/engine"
	"dietlumina/go/store"
)

func copyTestData(t *testing.T, dst string) {
	t.Helper()
	src := filepath.Join("..", "..", "core", "tests", "data")
	for _, n := range []string{"sample.jpg", "sample.heic"} {
		b, err := os.ReadFile(filepath.Join(src, n))
		if err != nil {
			t.Skip(err)
		}
		os.MkdirAll(filepath.Join(dst, "sub"), 0o755)
		os.WriteFile(filepath.Join(dst, n), b, 0o644)
		os.WriteFile(filepath.Join(dst, "sub", "nested_"+n), b, 0o644)
	}
	os.WriteFile(filepath.Join(dst, "notes.txt"), []byte("hello"), 0o644)
	os.WriteFile(filepath.Join(dst, ".hidden.jpg"), []byte("x"), 0o644)
}

func plan(in, out string) Plan {
	return Plan{
		Inputs: []string{in}, Recursive: true, Options: engine.DefaultOptions(), Photos: true, Heic: true,
		Output: config.Output{Mode: config.OutputFolder, Folder: out, KeepStructure: true, JpegExt: ".jpg"},
		Source: "test", Workers: 2, CopySkipped: true,
	}
}

func TestScanFilters(t *testing.T) {
	in := t.TempDir()
	copyTestData(t, in)
	items, err := Scan(context.Background(), plan(in, filepath.Join(in, "out")))
	if err != nil || len(items) != 4 {
		t.Fatalf("items=%d err=%v %+v", len(items), err, items)
	}
	p := plan(in, "")
	p.Heic = false
	items, _ = Scan(context.Background(), p)
	if len(items) != 2 {
		t.Fatalf("photos only: %d", len(items))
	}
	p.Recursive = false
	items, _ = Scan(context.Background(), p)
	if len(items) != 1 {
		t.Fatalf("non recursive: %d", len(items))
	}
}

func TestRunFolderMode(t *testing.T) {
	in, out := t.TempDir(), t.TempDir()
	copyTestData(t, in)
	st, err := store.Open(filepath.Join(t.TempDir(), "s.db"))
	if err != nil {
		t.Fatal(err)
	}
	defer st.Close()
	p := plan(in, out)
	items, _ := Scan(context.Background(), p)
	var mu sync.Mutex
	var events []Event
	sum := Run(context.Background(), p, items, st, func(e Event) { mu.Lock(); events = append(events, e); mu.Unlock() })
	if sum.Failed != 0 || sum.OK+sum.Skipped != 4 {
		t.Fatalf("%+v", sum)
	}
	for _, rel := range []string{"sample.jpg", "sub/nested_sample.jpg"} {
		if _, err := os.Stat(filepath.Join(out, rel)); err != nil {
			t.Fatalf("missing %s", rel)
		}
	}
	// HEIC converted next to the JPEG name would collide -> renamed " (1)".
	if _, err := os.Stat(filepath.Join(out, "sample (1).jpg")); err != nil {
		t.Fatal("expected conflict-renamed HEIC output")
	}
	if events[len(events)-1].Kind != EventFinished {
		t.Fatal("last event must be finished")
	}
	if st.Totals().Files == 0 {
		t.Fatal("stats not recorded")
	}
	// Originals untouched.
	if b, _ := os.ReadFile(filepath.Join(in, "sample.jpg")); len(b) == 0 {
		t.Fatal("original changed")
	}
}

func TestRunReplaceInPlace(t *testing.T) {
	in := t.TempDir()
	b, err := os.ReadFile(filepath.Join("..", "..", "core", "tests", "data", "sample.jpg"))
	if err != nil {
		t.Skip(err)
	}
	f := filepath.Join(in, "a.jpg")
	os.WriteFile(f, b, 0o644)
	p := plan(in, "")
	p.Output = config.Output{Mode: config.OutputSuffix, Suffix: "_dl"}
	items, _ := Scan(context.Background(), p)
	sum := Run(context.Background(), p, items, nil, nil)
	if sum.OK != 1 {
		t.Fatalf("%+v", sum)
	}
	nb, _ := os.ReadFile(filepath.Join(in, "a_dl.jpg"))
	if len(nb) == 0 || len(nb) >= len(b) {
		t.Fatalf("suffix output size %d vs %d", len(nb), len(b))
	}
}

func TestDestination(t *testing.T) {
	it := Item{Path: "/r/a/b/x.HEIC", Root: "/r", Format: engine.FormatHEIC}
	d, inPlace := Destination(it, config.Output{Mode: config.OutputFolder, Folder: "/o", KeepStructure: true, JpegExt: ".jpg"})
	if d != filepath.FromSlash("/o/a/b/x.jpg") || inPlace {
		t.Fatal(d)
	}
	it.Format = engine.FormatJPEG
	it.Path = "/r/x.jpg"
	if d, in := Destination(it, config.Output{Mode: config.OutputReplace}); d != "/r/x.jpg" || !in {
		t.Fatal(d)
	}
}
