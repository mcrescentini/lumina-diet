// Package video optimizes MP4/MOV files by driving an external ffmpeg process.
//
// Licensing: ffmpeg is never linked. It runs as a separate program (the bundled
// LGPL build, or the user's own), and only system/hardware encoders are used by
// default (VideoToolbox, NVENC, Quick Sync, Media Foundation, VA-API).
//
// Strategy: probe the source, encode a few short samples at fractions of the
// source bitrate, measure VMAF against the source, and pick the lowest bitrate
// that still meets the level's target. Then encode the whole file at that
// bitrate, copying audio and metadata.
package video

import (
	"bufio"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"math"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"runtime"
	"strconv"
	"strings"

	"dietlumina/go/engine"
	"dietlumina/go/pipeline"
)

// Marker written to the container comment to avoid re-processing.
const Marker = "DietLumina"

// Processor implements pipeline.VideoProcessor.
type Processor struct {
	FFmpeg, FFprobe string
	Encoder         Encoder
	HasVMAF         bool
	MinSaving       float64
}

// Encoder describes an HEVC encoder and how to drive it.
type Encoder struct {
	Name     string
	PreInput []string // e.g. VA-API device setup
	Filter   string   // video filter needed by the encoder (VA-API upload)
	Extra    []string
}

var candidates = map[string][]Encoder{
	"darwin": {{Name: "hevc_videotoolbox", Extra: []string{"-allow_sw", "1"}}},
	"windows": {
		{Name: "hevc_nvenc", Extra: []string{"-preset", "p5", "-rc", "vbr"}},
		{Name: "hevc_qsv"},
		{Name: "hevc_amf"},
		{Name: "hevc_mf", Extra: []string{"-hw_encoding", "1"}},
	},
	"linux": {
		{Name: "hevc_nvenc", Extra: []string{"-preset", "p5", "-rc", "vbr"}},
		{Name: "hevc_qsv"},
		{Name: "hevc_vaapi", PreInput: []string{"-vaapi_device", "/dev/dri/renderD128"},
			Filter: "format=nv12,hwupload"},
	},
}

// ErrNoFFmpeg is returned when ffmpeg cannot be found.
var ErrNoFFmpeg = errors.New("ffmpeg not found: install it or place it next to Diet Lumina")

// ErrNoEncoder is returned when no supported system encoder is available.
var ErrNoEncoder = errors.New("no hardware/system HEVC encoder available in ffmpeg")

// New locates ffmpeg (explicit path, next to the executable, then PATH) and
// picks the first available encoder.
func New(ffmpeg string) (*Processor, error) {
	if ffmpeg == "" {
		ffmpeg = find("ffmpeg")
	}
	if ffmpeg == "" {
		return nil, ErrNoFFmpeg
	}
	probe := filepath.Join(filepath.Dir(ffmpeg), exe("ffprobe"))
	if _, err := os.Stat(probe); err != nil {
		probe = find("ffprobe")
	}
	if probe == "" {
		return nil, errors.New("ffprobe not found next to ffmpeg")
	}
	p := &Processor{FFmpeg: ffmpeg, FFprobe: probe, MinSaving: 0.05}
	encs, _ := exec.Command(ffmpeg, "-hide_banner", "-encoders").Output()
	for _, c := range candidates[runtime.GOOS] {
		if regexp.MustCompile(`\s`+c.Name+`\s`).Match(encs) && p.encoderWorks(c) {
			p.Encoder = c
			break
		}
	}
	if p.Encoder.Name == "" {
		return nil, ErrNoEncoder
	}
	filters, _ := exec.Command(ffmpeg, "-hide_banner", "-filters").Output()
	p.HasVMAF = strings.Contains(string(filters), " libvmaf ")
	return p, nil
}

func exe(n string) string {
	if runtime.GOOS == "windows" {
		return n + ".exe"
	}
	return n
}

func find(name string) string {
	if self, err := os.Executable(); err == nil {
		dir := filepath.Dir(self)
		for _, c := range []string{filepath.Join(dir, exe(name)), filepath.Join(dir, "..", "Resources", exe(name))} {
			if _, err := os.Stat(c); err == nil {
				return c
			}
		}
	}
	if p, err := exec.LookPath(name); err == nil {
		return p
	}
	return ""
}

// encoderWorks runs a tiny encode to make sure the hardware is really usable.
func (p *Processor) encoderWorks(e Encoder) bool {
	args := append([]string{"-hide_banner", "-loglevel", "error"}, e.PreInput...)
	args = append(args, "-f", "lavfi", "-i", "testsrc2=size=256x144:rate=10:duration=0.5")
	if e.Filter != "" {
		args = append(args, "-vf", e.Filter)
	}
	args = append(args, "-c:v", e.Name, "-b:v", "500k")
	args = append(args, e.Extra...)
	args = append(args, "-f", "null", "-")
	return exec.Command(p.FFmpeg, args...).Run() == nil
}

// Info from ffprobe.
type Info struct {
	Duration float64
	Width    int
	Height   int
	Codec    string
	Bitrate  float64 // video bits/s
	FPS      float64
	Comment  string
	HasVideo bool
}

func (p *Processor) Probe(ctx context.Context, path string) (Info, error) {
	out, err := exec.CommandContext(ctx, p.FFprobe, "-v", "error", "-print_format", "json",
		"-show_format", "-show_streams", path).Output()
	if err != nil {
		return Info{}, fmt.Errorf("ffprobe: %w", err)
	}
	var j struct {
		Streams []struct {
			CodecType   string `json:"codec_type"`
			CodecName   string `json:"codec_name"`
			Width       int    `json:"width"`
			Height      int    `json:"height"`
			BitRate     string `json:"bit_rate"`
			AvgFrame    string `json:"avg_frame_rate"`
			Disposition struct {
				AttachedPic int `json:"attached_pic"`
			} `json:"disposition"`
		} `json:"streams"`
		Format struct {
			Duration string            `json:"duration"`
			BitRate  string            `json:"bit_rate"`
			Tags     map[string]string `json:"tags"`
		} `json:"format"`
	}
	if err := json.Unmarshal(out, &j); err != nil {
		return Info{}, err
	}
	var in Info
	in.Duration, _ = strconv.ParseFloat(j.Format.Duration, 64)
	for k, v := range j.Format.Tags {
		if strings.EqualFold(k, "comment") {
			in.Comment = v
		}
	}
	audio := 0.0
	for _, s := range j.Streams {
		switch s.CodecType {
		case "video":
			if in.HasVideo || s.Disposition.AttachedPic == 1 {
				continue
			}
			in.HasVideo = true
			in.Width, in.Height, in.Codec = s.Width, s.Height, s.CodecName
			in.Bitrate, _ = strconv.ParseFloat(s.BitRate, 64)
			if n, d, ok := strings.Cut(s.AvgFrame, "/"); ok {
				nf, _ := strconv.ParseFloat(n, 64)
				df, _ := strconv.ParseFloat(d, 64)
				if df > 0 {
					in.FPS = nf / df
				}
			}
		case "audio":
			b, _ := strconv.ParseFloat(s.BitRate, 64)
			audio += b
		}
	}
	if in.Bitrate == 0 { // MKV-style: estimate from the container
		total, _ := strconv.ParseFloat(j.Format.BitRate, 64)
		in.Bitrate = math.Max(total-audio, 0)
	}
	if !in.HasVideo {
		return in, errors.New("no video stream")
	}
	return in, nil
}

// TargetVMAF per level.
func TargetVMAF(l engine.Level) float64 {
	switch l {
	case engine.LevelMax:
		return 96
	case engine.LevelMedium:
		return 91
	}
	return 94
}

// Optimize implements pipeline.VideoProcessor.
func (p *Processor) Optimize(ctx context.Context, src, dst string, level engine.Level, progress func(float64)) (pipeline.VideoResult, error) {
	fi, err := os.Stat(src)
	if err != nil {
		return pipeline.VideoResult{Status: engine.StatusIO, Message: err.Error()}, nil
	}
	r := pipeline.VideoResult{InBytes: fi.Size(), OutBytes: fi.Size()}
	in, err := p.Probe(ctx, src)
	if err != nil {
		r.Status, r.Message = engine.StatusCorrupt, err.Error()
		return r, nil
	}
	if strings.HasPrefix(in.Comment, Marker) {
		r.Status, r.Skip, r.Message = engine.StatusSkipped, engine.SkipAlreadyOptimized, "already optimized by Diet Lumina"
		return r, nil
	}
	if in.Duration < 0.5 || in.Bitrate <= 0 || in.FPS <= 0 {
		r.Status, r.Skip, r.Message = engine.StatusSkipped, engine.SkipTooSmall, "video too short or unreadable bitrate"
		return r, nil
	}
	// Bits per pixel per frame: HEVC below ~0.04 is already very lean.
	bpp := in.Bitrate / (float64(in.Width*in.Height) * in.FPS)
	if in.Codec == "hevc" && bpp < 0.04 {
		r.Status, r.Skip, r.Message = engine.StatusSkipped, engine.SkipLowQuality, "already highly compressed"
		return r, nil
	}

	frac, score, err := p.search(ctx, src, in, level)
	if err != nil {
		if ctx.Err() != nil {
			r.Status = engine.StatusCancelled
			return r, nil
		}
		return r, err
	}
	if frac >= 1-p.MinSaving {
		r.Status, r.Skip, r.Message = engine.StatusSkipped, engine.SkipTargetUnreachable, "quality target needs the original bitrate"
		return r, nil
	}
	bitrate := in.Bitrate * frac
	if err := p.encode(ctx, src, dst, in, bitrate, 0, in.Duration, true, progress); err != nil {
		if ctx.Err() != nil {
			r.Status = engine.StatusCancelled
			return r, nil
		}
		return r, err
	}
	ofi, err := os.Stat(dst)
	if err != nil {
		return r, err
	}
	if float64(ofi.Size()) > float64(fi.Size())*(1-p.MinSaving) {
		r.Status, r.Skip, r.Message = engine.StatusSkipped, engine.SkipNoGain, "saving below threshold"
		return r, nil
	}
	r.Status, r.OutBytes, r.Score = engine.StatusOK, ofi.Size(), float32(score)
	r.Message = fmt.Sprintf("%s %.0f kbit/s VMAF %.1f", p.Encoder.Name, bitrate/1000, score)
	return r, nil
}

// samples returns up to three (start, length) windows spread over the video.
func samples(d float64) [][2]float64 {
	const l = 3.0
	if d <= l*2 {
		return [][2]float64{{0, d}}
	}
	return [][2]float64{{d * 0.15, l}, {d*0.5 - l/2, l}, {math.Max(d*0.85-l, 0), l}}
}

// search finds the lowest bitrate fraction that meets the VMAF target.
func (p *Processor) search(ctx context.Context, src string, in Info, level engine.Level) (float64, float64, error) {
	if !p.HasVMAF {
		// Conservative fixed ratios when VMAF is unavailable.
		return map[engine.Level]float64{engine.LevelMax: 0.7, engine.LevelHigh: 0.55, engine.LevelMedium: 0.4}[level], 0, nil
	}
	target := TargetVMAF(level)
	tmp, err := os.MkdirTemp("", "dlumina-video-")
	if err != nil {
		return 0, 0, err
	}
	defer os.RemoveAll(tmp)
	eval := func(frac float64) (float64, error) {
		worst := 100.0
		for i, s := range samples(in.Duration) {
			out := filepath.Join(tmp, fmt.Sprintf("s%d.mp4", i))
			if err := p.encode(ctx, src, out, in, in.Bitrate*frac, s[0], s[1], false, nil); err != nil {
				return 0, err
			}
			v, err := p.vmaf(ctx, src, out, in, s[0], s[1])
			if err != nil {
				return 0, err
			}
			worst = math.Min(worst, v)
		}
		return worst, nil
	}
	lo, hi := 0.12, 0.9
	vhi, err := eval(hi)
	if err != nil {
		return 0, 0, err
	}
	if vhi < target {
		return 1, vhi, nil
	}
	best, bestScore := hi, vhi
	for i := 0; i < 5 && hi-lo > 0.04; i++ {
		mid := math.Sqrt(lo * hi) // bitrate behaves roughly logarithmically
		v, err := eval(mid)
		if err != nil {
			return 0, 0, err
		}
		if v >= target {
			hi, best, bestScore = mid, mid, v
		} else {
			lo = mid
		}
	}
	return best, bestScore, nil
}

func (p *Processor) encode(ctx context.Context, src, dst string, in Info, bitrate, start, length float64,
	full bool, progress func(float64)) error {
	args := []string{"-hide_banner", "-loglevel", "error", "-y"}
	args = append(args, p.Encoder.PreInput...)
	if !full {
		args = append(args, "-ss", ff(start), "-t", ff(length))
	}
	args = append(args, "-i", src, "-map", "0:v:0", "-c:v", p.Encoder.Name, "-b:v", strconv.Itoa(int(bitrate)),
		"-maxrate", strconv.Itoa(int(bitrate*1.5)), "-bufsize", strconv.Itoa(int(bitrate*2)))
	if p.Encoder.Filter != "" {
		args = append(args, "-vf", p.Encoder.Filter)
	}
	args = append(args, p.Encoder.Extra...)
	args = append(args, "-tag:v", "hvc1")
	if full {
		args = append(args, "-map", "0:a?", "-c:a", "copy", "-map_metadata", "0",
			"-metadata", "comment="+Marker, "-movflags", "+faststart+use_metadata_tags",
			"-progress", "pipe:1", "-nostats")
	} else {
		args = append(args, "-an")
	}
	ext := strings.ToLower(filepath.Ext(dst))
	if ext == ".mov" {
		args = append(args, "-f", "mov")
	} else {
		args = append(args, "-f", "mp4")
	}
	args = append(args, dst)
	cmd := exec.CommandContext(ctx, p.FFmpeg, args...)
	var stderr strings.Builder
	cmd.Stderr = &stderr
	if full && progress != nil {
		out, err := cmd.StdoutPipe()
		if err != nil {
			return err
		}
		if err := cmd.Start(); err != nil {
			return err
		}
		sc := bufio.NewScanner(out)
		for sc.Scan() {
			if v, ok := strings.CutPrefix(sc.Text(), "out_time_us="); ok {
				us, _ := strconv.ParseFloat(v, 64)
				if in.Duration > 0 {
					progress(math.Min(us/1e6/in.Duration, 1))
				}
			}
		}
		if err := cmd.Wait(); err != nil {
			return fmt.Errorf("ffmpeg: %v: %s", err, lastLine(stderr.String()))
		}
		return nil
	}
	if err := cmd.Run(); err != nil {
		return fmt.Errorf("ffmpeg: %v: %s", err, lastLine(stderr.String()))
	}
	return nil
}

var vmafRe = regexp.MustCompile(`VMAF score[:=]\s*([0-9.]+)`)

func (p *Processor) vmaf(ctx context.Context, src, dist string, in Info, start, length float64) (float64, error) {
	scale := ""
	if in.Height > 1080 {
		scale = ",scale=-2:1080:flags=bicubic"
	}
	threads := runtime.NumCPU()
	if threads > 8 {
		threads = 8
	}
	lavfi := fmt.Sprintf("[0:v]setpts=PTS-STARTPTS%s[d];[1:v]setpts=PTS-STARTPTS%s[r];[d][r]libvmaf=n_threads=%d:n_subsample=2",
		scale, scale, threads)
	cmd := exec.CommandContext(ctx, p.FFmpeg, "-hide_banner", "-nostats", "-i", dist,
		"-ss", ff(start), "-t", ff(length), "-i", src, "-lavfi", lavfi, "-f", "null", "-")
	out, err := cmd.CombinedOutput()
	if err != nil {
		return 0, fmt.Errorf("vmaf: %v: %s", err, lastLine(string(out)))
	}
	m := vmafRe.FindAllSubmatch(out, -1)
	if len(m) == 0 {
		return 0, errors.New("vmaf: score not found")
	}
	return strconv.ParseFloat(string(m[len(m)-1][1]), 64)
}

func ff(v float64) string { return strconv.FormatFloat(v, 'f', 3, 64) }

func lastLine(s string) string {
	s = strings.TrimSpace(s)
	if i := strings.LastIndexByte(s, '\n'); i >= 0 {
		return s[i+1:]
	}
	return s
}

var _ pipeline.VideoProcessor = (*Processor)(nil)
