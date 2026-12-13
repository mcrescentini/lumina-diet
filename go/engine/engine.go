//go:build !nocgo

// Package engine binds the Diet Lumina C++ core (libdlumina) through cgo.
package engine

/*
#cgo CFLAGS: -I${SRCDIR}/../../core/include
#cgo LDFLAGS: -L${SRCDIR}/../../build/core -ldlumina_all
#cgo pkg-config: lcms2 libheif libjpeg libhwy
#cgo darwin LDFLAGS: -lc++
#cgo linux LDFLAGS: -lstdc++ -lm -lpthread
// On Windows the static Highway (from pkg-config, appended after these flags) needs
// libstdc++ after it: name it here first, since MinGW ld resolves archives in order.
#cgo windows LDFLAGS: -lhwy -lstdc++ -lpthread
#include <stdlib.h>
#include "dlumina/dlumina.h"
*/
import "C"

import (
	"context"
	"errors"
	"runtime"
	"sync/atomic"
	"time"
	"unsafe"
)

// Version returns the core engine version.
func Version() string { return C.GoString(C.dl_version()) }

// Engine wraps one native engine instance. Not safe for concurrent use:
// create one Engine per worker goroutine.
type Engine struct{ p *C.dl_engine }

// New creates a native engine.
func New() (*Engine, error) {
	p := C.dl_engine_new()
	if p == nil {
		return nil, errors.New("dlumina: engine allocation failed")
	}
	return &Engine{p: p}, nil
}

// Close frees the native engine. Safe to call more than once.
func (e *Engine) Close() {
	if e.p != nil {
		C.dl_engine_free(e.p)
		e.p = nil
	}
}

func toC(o Options) C.dl_options {
	var c C.dl_options
	C.dl_options_default(&c)
	c.level = C.int32_t(o.Level)
	c.progressive = C.int32_t(o.Progressive)
	c.metadata = C.int32_t(o.Metadata)
	c.resize_mode = C.int32_t(o.ResizeMode)
	c.resize_a = C.uint32_t(o.ResizeA)
	c.resize_b = C.uint32_t(o.ResizeB)
	c.color = C.int32_t(o.Color)
	c.skip_low_quality = b2i(o.SkipLowQuality)
	c.force = b2i(o.Force)
	c.allow_secondary = b2i(o.AllowSecondary)
	c.min_saving = C.float(o.MinSaving)
	c.target_score = C.float(o.TargetScore)
	c.max_distance = C.float(o.MaxDistance)
	return c
}

func b2i(b bool) C.int32_t {
	if b {
		return 1
	}
	return 0
}

// Optimize optimizes a JPEG or converts a HEIC into an optimized JPEG.
// On StatusOK the returned slice holds the new file. Cancelling ctx aborts the
// native call as soon as possible (Result.Status == StatusCancelled).
func (e *Engine) Optimize(ctx context.Context, data []byte, o Options) ([]byte, Result, error) {
	if e.p == nil {
		return nil, Result{}, errors.New("dlumina: engine closed")
	}
	if len(data) == 0 {
		return nil, Result{Status: StatusFormat, Message: "empty file"}, nil
	}
	copts := toC(o)
	var res C.dl_result
	res.struct_size = C.uint32_t(unsafe.Sizeof(res))

	// Cancellation flag in C memory, set from a watcher goroutine.
	flag := (*C.int32_t)(C.malloc(C.size_t(unsafe.Sizeof(C.int32_t(0)))))
	*flag = 0
	defer C.free(unsafe.Pointer(flag))
	var done atomic.Bool
	stop := make(chan struct{})
	go func() {
		select {
		case <-ctx.Done():
			if !done.Load() {
				atomic.StoreInt32((*int32)(unsafe.Pointer(flag)), 1)
			}
		case <-stop:
		}
	}()

	var out *C.uint8_t
	var outLen C.size_t
	start := time.Now()
	st := C.dl_optimize(e.p, (*C.uint8_t)(unsafe.Pointer(&data[0])), C.size_t(len(data)), &copts,
		&out, &outLen, &res, (*C.int32_t)(flag))
	done.Store(true)
	close(stop)
	runtime.KeepAlive(data)

	r := Result{
		Status:       Status(st),
		SkipReason:   SkipReason(res.skip_reason),
		InputFormat:  Format(res.input_format),
		InBytes:      int64(res.in_bytes),
		OutBytes:     int64(res.out_bytes),
		Distance:     float32(res.distance),
		Score:        float32(res.score),
		InputQuality: int(res.estimated_input_quality),
		Width:        int(res.width),
		Height:       int(res.height),
		Iterations:   int(res.iterations),
		Elapsed:      time.Since(start),
		Message:      C.GoString(&res.message[0]),
	}
	if st != C.DL_OK || out == nil {
		return nil, r, nil
	}
	buf := C.GoBytes(unsafe.Pointer(out), C.int(outLen))
	C.dl_free_buffer(out)
	return buf, r, nil
}

// Compare returns the SSIMULACRA2 score of b against a (same pixel size).
func Compare(a, b []byte) (float64, error) {
	if len(a) == 0 || len(b) == 0 {
		return 0, errors.New("dlumina: empty input")
	}
	var s C.double
	st := C.dl_compare((*C.uint8_t)(unsafe.Pointer(&a[0])), C.size_t(len(a)),
		(*C.uint8_t)(unsafe.Pointer(&b[0])), C.size_t(len(b)), &s)
	runtime.KeepAlive(a)
	runtime.KeepAlive(b)
	if st != C.DL_OK {
		return 0, errors.New("dlumina: compare failed: " + Status(st).String())
	}
	return float64(s), nil
}

// DetectFormat inspects the first bytes of a file.
func DetectFormat(head []byte) Format {
	if len(head) == 0 {
		return FormatUnknown
	}
	f := C.dl_detect_format((*C.uint8_t)(unsafe.Pointer(&head[0])), C.size_t(len(head)))
	runtime.KeepAlive(head)
	return Format(f)
}
