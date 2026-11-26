package fsutil

import (
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestWriteCommitAndTimes(t *testing.T) {
	dir := t.TempDir()
	src := filepath.Join(dir, "a.jpg")
	if err := os.WriteFile(src, []byte("old"), 0o640); err != nil {
		t.Fatal(err)
	}
	old := time.Date(2020, 5, 6, 7, 8, 9, 0, time.UTC)
	os.Chtimes(src, old, old)
	fi, _ := os.Stat(src)

	tmp, err := WriteTemp(dir, []byte("new"), fi.Mode())
	if err != nil || !IsTemp(tmp) {
		t.Fatal(err, tmp)
	}
	if err := CopyTimes(fi, tmp); err != nil {
		t.Fatal(err)
	}
	if err := Commit(tmp, src, false); err != nil {
		t.Fatal(err)
	}
	b, _ := os.ReadFile(src)
	fi2, _ := os.Stat(src)
	if string(b) != "new" || !fi2.ModTime().Equal(old) {
		t.Fatalf("content=%q mtime=%v", b, fi2.ModTime())
	}
}

func TestResolveConflict(t *testing.T) {
	dir := t.TempDir()
	p := filepath.Join(dir, "x.jpg")
	if got, _ := ResolveConflict(p, ConflictRename); got != p {
		t.Fatal(got)
	}
	os.WriteFile(p, nil, 0o644)
	got, _ := ResolveConflict(p, ConflictRename)
	if got != filepath.Join(dir, "x (1).jpg") {
		t.Fatal(got)
	}
	if _, err := ResolveConflict(p, ConflictSkip); err != ErrExists {
		t.Fatal(err)
	}
}

func TestHidden(t *testing.T) {
	if !IsHidden("/a/.DS_Store") || IsHidden("/a/photo.jpg") {
		t.Fatal("hidden detection")
	}
}
