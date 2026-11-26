//go:build !nocgo

package engine

import (
	"context"
	"os"
	"path/filepath"
	"testing"
)

func sample(t *testing.T) []byte {
	t.Helper()
	b, err := os.ReadFile(filepath.Join("..", "..", "core", "tests", "data", "sample.heic"))
	if err != nil {
		t.Skip("no sample: ", err)
	}
	return b
}

func TestVersionAndLifecycle(t *testing.T) {
	if Version() == "" {
		t.Fatal("empty version")
	}
	e, err := New()
	if err != nil {
		t.Fatal(err)
	}
	e.Close()
	e.Close() // idempotent
}

func TestHeicToJpegAndSkipSecondPass(t *testing.T) {
	in := sample(t)
	if DetectFormat(in[:32]) != FormatHEIC {
		t.Fatal("expected HEIC")
	}
	e, _ := New()
	defer e.Close()
	out, r, err := e.Optimize(context.Background(), in, DefaultOptions())
	if err != nil || r.Status != StatusOK {
		t.Fatalf("status=%v err=%v msg=%s", r.Status, err, r.Message)
	}
	if DetectFormat(out) != FormatJPEG || r.InputFormat != FormatHEIC || r.Score < 85 {
		t.Fatalf("bad result %+v", r)
	}
	_, r2, _ := e.Optimize(context.Background(), out, DefaultOptions())
	if r2.Status != StatusSkipped || r2.SkipReason != SkipAlreadyOptimized {
		t.Fatalf("second pass: %+v", r2)
	}
	s, err := Compare(out, out)
	if err != nil || s < 99.9 {
		t.Fatalf("compare self = %v %v", s, err)
	}
}

func TestCancelled(t *testing.T) {
	in := sample(t)
	e, _ := New()
	defer e.Close()
	ctx, cancel := context.WithCancel(context.Background())
	cancel()
	_, r, _ := e.Optimize(ctx, in, DefaultOptions())
	// Cancellation is cooperative: either it was noticed, or the file finished quickly.
	if r.Status != StatusCancelled && r.Status != StatusOK {
		t.Fatalf("unexpected status %v", r.Status)
	}
}

func TestGarbage(t *testing.T) {
	e, _ := New()
	defer e.Close()
	_, r, _ := e.Optimize(context.Background(), []byte("not an image"), DefaultOptions())
	if r.Status != StatusFormat {
		t.Fatalf("got %v", r.Status)
	}
}
