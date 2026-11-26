//go:build !nocgo

// Package engine binds the Diet Lumina C++ core (libdlumina) through cgo.
package engine

/*
#cgo CFLAGS: -I${SRCDIR}/../../core/include
#cgo LDFLAGS: -L${SRCDIR}/../../build/core -ldlumina
#cgo darwin LDFLAGS: -lc++
#cgo linux LDFLAGS: -lstdc++ -lm
#cgo windows LDFLAGS: -lstdc++
#include "dlumina/dlumina.h"
*/
import "C"

import "errors"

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
