//go:build !nocgo

package engine

import "testing"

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
