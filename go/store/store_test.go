package store

import (
	"os"
	"path/filepath"
	"testing"
)

func TestRecordAndQuery(t *testing.T) {
	dir := t.TempDir()
	s, err := Open(filepath.Join(dir, "state.db"))
	if err != nil {
		t.Fatal(err)
	}
	defer s.Close()
	f := filepath.Join(dir, "a.jpg")
	os.WriteFile(f, []byte("x"), 0o644)
	fi, _ := os.Stat(f)
	if s.Unchanged(f, fi) {
		t.Fatal("should be unknown")
	}
	if err := s.Record(f, fi, LogEntry{Source: "cli", Path: f, Status: 0, BytesIn: 100, BytesOut: 40}, 1); err != nil {
		t.Fatal(err)
	}
	s.Record("b", nil, LogEntry{Source: "auto1", Path: "b", Status: 1}, 1)
	if !s.Unchanged(f, fi) {
		t.Fatal("should be unchanged")
	}
	tot := s.Totals()
	if tot.Files != 1 || tot.Skipped != 1 || tot.Saved() != 60 {
		t.Fatalf("%+v", tot)
	}
	if r := s.Recent(10, ""); len(r) != 2 || r[0].Path != "b" {
		t.Fatalf("%+v", r)
	}
	if r := s.Recent(10, "cli"); len(r) != 1 {
		t.Fatalf("%+v", r)
	}
}
