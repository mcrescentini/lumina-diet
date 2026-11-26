package engine

import (
	"fmt"
	"time"
)

// Level of quality/size trade-off.
type Level int

const (
	LevelMax    Level = 0 // highest quality
	LevelHigh   Level = 1 // default
	LevelMedium Level = 2 // smaller files, web/sharing
)

// Progressive JPEG policy.
const (
	ProgressiveKeep   = 0
	ProgressiveNever  = 1
	ProgressiveAlways = 2
)

// Metadata policy.
const (
	MetadataKeep     = 0
	MetadataStripGPS = 1
	MetadataStripAll = 2
)

// Resize modes.
const (
	ResizeNone       = 0
	ResizePercent    = 1
	ResizeLongEdge   = 2
	ResizeBox        = 3
	ResizeMegapixels = 4 // ResizeA = megapixels * 100
)

// Color policy.
const (
	ColorAuto = 0 // JPEG: keep profile; HEIC: convert to sRGB
	ColorKeep = 1
	ColorSRGB = 2
)

// Options mirror dl_options.
type Options struct {
	Level          Level   `json:"level"`
	Progressive    int     `json:"progressive"`
	Metadata       int     `json:"metadata"`
	ResizeMode     int     `json:"resizeMode"`
	ResizeA        uint32  `json:"resizeA"`
	ResizeB        uint32  `json:"resizeB"`
	Color          int     `json:"color"`
	SkipLowQuality bool    `json:"skipLowQuality"`
	Force          bool    `json:"force"`
	AllowSecondary bool    `json:"allowSecondary"`
	MinSaving      float32 `json:"minSaving"`
	TargetScore    float32 `json:"-"`
	MaxDistance    float32 `json:"-"`
}

// DefaultOptions returns the recommended defaults.
func DefaultOptions() Options {
	return Options{Level: LevelHigh, SkipLowQuality: true, MinSaving: 0.05}
}

// Status of an optimization.
type Status int

const (
	StatusOK          Status = 0
	StatusSkipped     Status = 1
	StatusIO          Status = -1
	StatusFormat      Status = -2
	StatusCorrupt     Status = -3
	StatusUnsupported Status = -4
	StatusTooLarge    Status = -5
	StatusCancelled   Status = -6
	StatusArgs        Status = -7
	StatusInternal    Status = -100
)

func (s Status) String() string {
	switch s {
	case StatusOK:
		return "ok"
	case StatusSkipped:
		return "skipped"
	case StatusIO:
		return "io-error"
	case StatusFormat:
		return "unsupported-format"
	case StatusCorrupt:
		return "corrupt"
	case StatusUnsupported:
		return "unsupported"
	case StatusTooLarge:
		return "too-large"
	case StatusCancelled:
		return "cancelled"
	case StatusArgs:
		return "bad-arguments"
	case StatusInternal:
		return "internal-error"
	}
	return fmt.Sprintf("status(%d)", int(s))
}

// SkipReason explains a StatusSkipped result.
type SkipReason int

const (
	SkipNone              SkipReason = 0
	SkipAlreadyOptimized  SkipReason = 1
	SkipLowQuality        SkipReason = 2
	SkipNoGain            SkipReason = 3
	SkipTooSmall          SkipReason = 4
	SkipSecondaryImages   SkipReason = 5
	SkipCMYK              SkipReason = 6
	SkipTargetUnreachable SkipReason = 7
)

func (s SkipReason) String() string {
	switch s {
	case SkipAlreadyOptimized:
		return "already-optimized"
	case SkipLowQuality:
		return "already-compressed"
	case SkipNoGain:
		return "no-gain"
	case SkipTooSmall:
		return "too-small"
	case SkipSecondaryImages:
		return "secondary-images"
	case SkipCMYK:
		return "cmyk"
	case SkipTargetUnreachable:
		return "quality-limit"
	}
	return ""
}

// Format of an input file.
type Format int

const (
	FormatUnknown Format = 0
	FormatJPEG    Format = 1
	FormatHEIC    Format = 2
)

func (f Format) String() string {
	switch f {
	case FormatJPEG:
		return "jpeg"
	case FormatHEIC:
		return "heic"
	}
	return "unknown"
}

// Result mirrors dl_result.
type Result struct {
	Status       Status        `json:"status"`
	SkipReason   SkipReason    `json:"skipReason"`
	InputFormat  Format        `json:"inputFormat"`
	InBytes      int64         `json:"inBytes"`
	OutBytes     int64         `json:"outBytes"`
	Distance     float32       `json:"distance"`
	Score        float32       `json:"score"`
	InputQuality int           `json:"inputQuality"`
	Width        int           `json:"width"`
	Height       int           `json:"height"`
	Iterations   int           `json:"iterations"`
	Elapsed      time.Duration `json:"elapsed"`
	Message      string        `json:"message"`
}
