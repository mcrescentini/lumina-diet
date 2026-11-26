package video

import (
	"context"
	"os"
	"os/exec"
	"path/filepath"
	"testing"

	"dietlumina/go/engine"
)

func TestOptimizeSynthetic(t *testing.T) {
	p, err := New("")
	if err != nil {
		t.Skip(err)
	}
	dir := t.TempDir()
	src := filepath.Join(dir, "in.mp4")
	// High-bitrate H.264 source (as a phone would record), generated with the
	// system encoder to avoid depending on GPL encoders.
	gen := exec.Command(p.FFmpeg, "-hide_banner", "-loglevel", "error", "-f", "lavfi",
		"-i", "testsrc2=size=1280x720:rate=30:duration=8", "-f", "lavfi", "-i", "sine=duration=8",
		"-c:v", "h264_videotoolbox", "-b:v", "20M", "-c:a", "aac", "-shortest", src)
	if p.Encoder.Name != "hevc_videotoolbox" {
		t.Skip("synthetic source generation only wired for macOS")
	}
	if out, err := gen.CombinedOutput(); err != nil {
		t.Fatalf("%v %s", err, out)
	}
	dst := filepath.Join(dir, "out.mp4")
	var last float64
	r, err := p.Optimize(context.Background(), src, dst, engine.LevelHigh, func(f float64) { last = f })
	if err != nil {
		t.Fatal(err)
	}
	if r.Status != engine.StatusOK || r.OutBytes >= r.InBytes {
		t.Fatalf("%+v", r)
	}
	if last < 0.9 {
		t.Fatalf("progress ended at %.2f", last)
	}
	info, err := p.Probe(context.Background(), dst)
	if err != nil || info.Codec != "hevc" || info.Comment != Marker {
		t.Fatalf("%+v %v", info, err)
	}
	t.Logf("%s  %d -> %d", r.Message, r.InBytes, r.OutBytes)
	// Second pass must skip.
	r2, _ := p.Optimize(context.Background(), dst, filepath.Join(dir, "o2.mp4"), engine.LevelHigh, nil)
	if r2.Skip != engine.SkipAlreadyOptimized {
		t.Fatalf("%+v", r2)
	}
	os.Remove(dst)
}
