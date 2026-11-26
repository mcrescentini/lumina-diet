//go:build nocgo

// Package engine — stub used to build the UI without the native core.
package engine

import (
	"context"
	"errors"
)

var errNoEngine = errors.New("dlumina: built without native engine (nocgo)")

func Version() string { return "0.0.0-nocgo" }

type Engine struct{}

func New() (*Engine, error) { return &Engine{}, nil }

func (e *Engine) Close() {}

func (e *Engine) Optimize(ctx context.Context, data []byte, o Options) ([]byte, Result, error) {
	return nil, Result{Status: StatusInternal, Message: errNoEngine.Error()}, errNoEngine
}

func Compare(a, b []byte) (float64, error) { return 0, errNoEngine }

func DetectFormat(head []byte) Format {
	if len(head) >= 3 && head[0] == 0xFF && head[1] == 0xD8 && head[2] == 0xFF {
		return FormatJPEG
	}
	if len(head) >= 12 && string(head[4:8]) == "ftyp" {
		switch string(head[8:12]) {
		case "heic", "heix", "heim", "heis", "hevc", "hevx", "mif1", "msf1", "heif":
			return FormatHEIC
		}
	}
	return FormatUnknown
}
