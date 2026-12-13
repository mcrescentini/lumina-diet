// Package agent runs automations in the background and serves the IPC API.
package agent

import (
	"context"
	"log"
	"sync"
	"sync/atomic"
	"time"

	"dietlumina/go/config"
	"dietlumina/go/engine"
	"dietlumina/go/i18n"
	"dietlumina/go/ipc"
	"dietlumina/go/pipeline"
	"dietlumina/go/store"
	"dietlumina/go/video"
	"dietlumina/go/watch"
)

// Agent owns the watchers.
type Agent struct {
	Version string
	Store   *store.Store
	Notify  func(title, body string) // optional desktop notification

	mu       sync.Mutex
	ctx      context.Context
	quit     context.CancelFunc
	runners  map[string]*running
	paused   atomic.Bool
	video    pipeline.VideoProcessor
	videoErr string
	lang     string // language of notifications, from the settings
}

type running struct {
	cancel context.CancelFunc
	status ipc.AutoStatus
}

// New prepares an agent; call Start.
func New(version string, st *store.Store) *Agent {
	a := &Agent{Version: version, Store: st, runners: map[string]*running{}}
	if vp, err := video.New(""); err == nil {
		a.video = vp
	} else {
		a.videoErr = err.Error()
	}
	return a
}

// Start loads settings and starts the enabled automations. quit is called on /quit.
func (a *Agent) Start(ctx context.Context, quit context.CancelFunc) error {
	a.ctx, a.quit = ctx, quit
	return a.Reload()
}

// Reload re-reads settings and restarts watchers whose rule changed.
func (a *Agent) Reload() error {
	s, err := config.Load()
	if err != nil {
		log.Printf("settings: %v", err)
	}
	a.mu.Lock()
	defer a.mu.Unlock()
	a.lang = i18n.Resolve(s.Language)
	for id, r := range a.runners {
		r.cancel()
		delete(a.runners, id)
	}
	for _, auto := range s.Automations {
		auto := auto
		st := ipc.AutoStatus{ID: auto.ID, Name: auto.Name, Active: auto.Enabled}
		if !auto.Enabled {
			a.runners[auto.ID] = &running{cancel: func() {}, status: st}
			continue
		}
		if err := auto.Validate(); err != nil {
			st.Active, st.LastError = false, err.Error()
			a.runners[auto.ID] = &running{cancel: func() {}, status: st}
			continue
		}
		rctx, cancel := context.WithCancel(a.ctx)
		rr := &running{cancel: cancel, status: st}
		a.runners[auto.ID] = rr
		w := &watch.Runner{
			Auto: auto, Store: a.Store, Workers: 2, Paused: a.paused.Load,
			Emit: func(e pipeline.Event) { a.onEvent(auto, e) },
		}
		if auto.Videos && s.VideoEnabled {
			w.Video = a.video
		}
		go func() {
			if err := w.Run(rctx); err != nil {
				a.mu.Lock()
				rr.status.Active, rr.status.LastError = false, err.Error()
				a.mu.Unlock()
			}
		}()
	}
	return nil
}

func (a *Agent) onEvent(auto config.Automation, e pipeline.Event) {
	a.mu.Lock()
	r := a.runners[auto.ID]
	if r == nil {
		a.mu.Unlock()
		return
	}
	switch e.Kind {
	case pipeline.EventStarted:
		r.status.Busy = true
	case pipeline.EventFileDone:
		r.status.LastFile, r.status.LastRun = e.Item.Path, time.Now()
		switch e.Result.Status {
		case engine.StatusOK:
			r.status.Files++
			r.status.Saved += e.Result.InBytes - e.Result.OutBytes
			r.status.LastError = ""
		case engine.StatusSkipped, engine.StatusCancelled:
		default:
			r.status.LastError = e.Result.Message
		}
	case pipeline.EventFinished:
		r.status.Busy = false
	}
	lang := a.lang
	a.mu.Unlock()
	if e.Kind == pipeline.EventFinished && a.Notify != nil && e.Summary != nil && e.Summary.OK > 0 {
		a.Notify("Diet Lumina — "+auto.Name, pipeline.LocalSummary(*e.Summary, lang))
	}
}

// Status implements ipc.Handler.
func (a *Agent) Status() ipc.Status {
	a.mu.Lock()
	defer a.mu.Unlock()
	s := ipc.Status{Version: a.Version, Paused: a.paused.Load(), Totals: a.Store.Totals(),
		VideoReady: a.video != nil, VideoError: a.videoErr}
	for _, r := range a.runners {
		s.Automations = append(s.Automations, r.status)
	}
	return s
}

// Recent implements ipc.Handler.
func (a *Agent) Recent(n int) []store.LogEntry { return a.Store.Recent(n, "") }

// SetPaused implements ipc.Handler.
func (a *Agent) SetPaused(p bool) { a.paused.Store(p) }

// Quit implements ipc.Handler.
func (a *Agent) Quit() {
	if a.quit != nil {
		a.quit()
	}
}

var _ ipc.Handler = (*Agent)(nil)
