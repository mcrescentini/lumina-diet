//go:build nocgo

// Package engine — stub used to build the UI without the native core.
package engine

import "errors"

func Version() string { return "0.0.0-nocgo" }

type Engine struct{}

func New() (*Engine, error) { return nil, errors.New("dlumina: built without native engine (nocgo)") }

func (e *Engine) Close() {}
