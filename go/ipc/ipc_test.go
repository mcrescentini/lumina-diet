package ipc

import (
	"context"
	"net/http"
	"path/filepath"
	"sync/atomic"
	"testing"
	"time"

	"dietlumina/go/store"
)

type fake struct{ paused, reloads atomic.Int32 }

func (f *fake) Status() Status                { return Status{Version: "t", Paused: f.paused.Load() == 1} }
func (f *fake) Recent(n int) []store.LogEntry { return []store.LogEntry{{Path: "x"}} }
func (f *fake) Reload() error                 { f.reloads.Add(1); return nil }
func (f *fake) SetPaused(p bool) {
	if p {
		f.paused.Store(1)
	} else {
		f.paused.Store(0)
	}
}
func (f *fake) Quit() {}

func TestRoundTrip(t *testing.T) {
	ep := filepath.Join(t.TempDir(), "agent.json")
	f := &fake{}
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	go Serve(ctx, f, ep, "t")
	var c *Client
	var err error
	for i := 0; i < 50; i++ {
		if c, err = Dial(ep); err == nil {
			break
		}
		time.Sleep(20 * time.Millisecond)
	}
	if err != nil {
		t.Fatal(err)
	}
	c.Pause()
	if s, _ := c.Status(); !s.Paused {
		t.Fatal("not paused")
	}
	c.Reload()
	if f.reloads.Load() != 1 {
		t.Fatal("reload")
	}
	if r, _ := c.Recent(5); len(r) != 1 {
		t.Fatal("recent")
	}
	// Without token / with Origin header -> 401.
	resp, _ := http.Get(c.url + "/status")
	if resp.StatusCode != 401 {
		t.Fatal("expected 401")
	}
	req, _ := http.NewRequest("GET", c.url+"/status", nil)
	req.Header.Set("Authorization", "Bearer "+c.ep.Token)
	req.Header.Set("Origin", "http://evil.example")
	resp, _ = http.DefaultClient.Do(req)
	if resp.StatusCode != 401 {
		t.Fatal("expected 401 with Origin")
	}
}
