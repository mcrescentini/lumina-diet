package main

import (
	"context"
	"crypto/rand"
	"encoding/hex"
	"errors"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"sync"
	"time"

	"github.com/wailsapp/wails/v2/pkg/menu"
	wr "github.com/wailsapp/wails/v2/pkg/runtime"

	"dietlumina/go/autostart"
	"dietlumina/go/config"
	"dietlumina/go/engine"
	"dietlumina/go/i18n"
	"dietlumina/go/ipc"
	"dietlumina/go/notify"
	"dietlumina/go/pipeline"
	"dietlumina/go/store"
	"dietlumina/go/video"
)

// Service is bound to the frontend.
type Service struct {
	ctx context.Context
	st  *store.Store

	mu       sync.Mutex
	cancel   context.CancelFunc
	running  bool
	pending  []string // files opened before the UI was ready
	uiReady  bool
	video    pipeline.VideoProcessor
	videoErr error
	videoOne sync.Once

	lang string                       // resolved UI language for Go-side strings ("it", "en")
	menu func(lang string) *menu.Menu // rebuilds the native menu after a language change
}

// language is the current language for Go-side strings.
func (s *Service) language() string {
	s.mu.Lock()
	defer s.mu.Unlock()
	return s.lang
}

// tr translates a Go-side string into the current language.
func (s *Service) tr(key string, args ...any) string { return i18n.T(s.language(), key, args...) }

// errText is a localized message for the errors the user can act on.
func (s *Service) errText(err error) string {
	switch {
	case err == nil:
		return ""
	case errors.Is(err, video.ErrNoFFmpeg):
		return s.tr("err.noFFmpeg")
	case errors.Is(err, video.ErrNoEncoder):
		return s.tr("err.noEncoder")
	}
	return err.Error()
}

func NewService() *Service { return &Service{} }

func (s *Service) startup(ctx context.Context) {
	s.ctx = ctx
	st, err := store.Open(config.Path("state-app.db"))
	if err != nil {
		wr.LogErrorf(ctx, "store: %v", err)
	}
	s.st = st
	wr.OnFileDrop(ctx, func(x, y int, paths []string) { s.emitDrop(paths) })
}

func (s *Service) shutdown(ctx context.Context) {
	s.Cancel()
	s.st.Close()
}

// openFiles handles "Open with" / Dock drops (macOS).
func (s *Service) openFiles(path string) {
	s.mu.Lock()
	ready := s.uiReady
	if !ready {
		s.pending = append(s.pending, path)
	}
	s.mu.Unlock()
	if ready {
		s.emitDrop([]string{path})
	}
}

func (s *Service) emitDrop(paths []string) {
	if s.ctx != nil {
		wr.WindowShow(s.ctx)
		wr.EventsEmit(s.ctx, "drop", paths)
	}
}

// UIReady is called by the frontend once listeners are registered; returns
// paths opened before that (command line or Finder).
func (s *Service) UIReady() []string {
	s.mu.Lock()
	defer s.mu.Unlock()
	s.uiReady = true
	p := s.pending
	s.pending = nil
	for _, a := range os.Args[1:] {
		if !strings.HasPrefix(a, "-") {
			if _, err := os.Stat(a); err == nil {
				p = append(p, a)
			}
		}
	}
	return p
}

// ---- Settings ---------------------------------------------------------------

func (s *Service) GetSettings() config.Settings {
	cfg, err := config.Load()
	if err != nil {
		wr.LogWarningf(s.ctx, "settings: %v", err)
	}
	return cfg
}

func (s *Service) SaveSettings(cfg config.Settings) error {
	if err := config.Save(cfg); err != nil {
		return err
	}
	lang := i18n.Resolve(cfg.Language)
	s.mu.Lock()
	changed := lang != s.lang
	s.lang = lang
	s.mu.Unlock()
	if changed && s.menu != nil && s.ctx != nil {
		wr.MenuSetApplicationMenu(s.ctx, s.menu(lang))
		wr.MenuUpdateApplicationMenu(s.ctx)
	}
	if c, err := ipc.Dial(config.Path("agent.json")); err == nil {
		_ = c.Reload()
	}
	return nil
}

func (s *Service) DefaultSettings() config.Settings { return config.Defaults() }

// NewAutomation returns a pre-filled automation rule.
func (s *Service) NewAutomation() config.Automation {
	b := make([]byte, 6)
	_, _ = rand.Read(b)
	d := config.Defaults()
	return config.Automation{ID: hex.EncodeToString(b), Enabled: true, Recursive: true, Photos: true, Heic: true,
		Options: d.Options, Output: config.Output{Mode: config.OutputReplace, KeepStructure: true, JpegExt: ".jpg", HeicOriginal: "keep"},
		Created: time.Now()}
}

// ValidateAutomation returns "" when the rule is valid.
func (s *Service) ValidateAutomation(a config.Automation) string {
	if err := a.Validate(); err != nil {
		return err.Error()
	}
	return ""
}

// ---- Dialogs / OS ------------------------------------------------------------

func (s *Service) PickFiles() ([]string, error) {
	return wr.OpenMultipleFilesDialog(s.ctx, wr.OpenDialogOptions{
		Title: "Diet Lumina",
		Filters: []wr.FileFilter{{DisplayName: s.tr("filter.media"),
			Pattern: "*.jpg;*.jpeg;*.jpe;*.heic;*.heif;*.hif;*.mp4;*.mov;*.m4v"}},
	})
}

func (s *Service) PickFolder(title string) (string, error) {
	return wr.OpenDirectoryDialog(s.ctx, wr.OpenDialogOptions{Title: title, CanCreateDirectories: true})
}

// Reveal shows a file in Finder / Explorer / the file manager.
func (s *Service) Reveal(path string) error {
	switch runtime.GOOS {
	case "darwin":
		return exec.Command("open", "-R", path).Start()
	case "windows":
		return exec.Command("explorer", "/select,", path).Start()
	default:
		dir := path
		if fi, err := os.Stat(path); err == nil && !fi.IsDir() {
			dir = filepath.Dir(path)
		}
		return exec.Command("xdg-open", dir).Start()
	}
}

func (s *Service) OpenURL(url string) {
	if strings.HasPrefix(url, "https://") {
		wr.BrowserOpenURL(s.ctx, url)
	}
}

// ---- Batch ------------------------------------------------------------------

// BatchRequest from the UI.
type BatchRequest struct {
	Paths  []string       `json:"paths"`
	Mode   string         `json:"mode"` // "photos" | "heic" | "videos"
	Output *config.Output `json:"output,omitempty"`
}

func (s *Service) videoProcessor() (pipeline.VideoProcessor, string) {
	s.videoOne.Do(func() {
		vp, err := video.New("")
		if err != nil {
			s.videoErr = err
			return
		}
		s.video = vp
	})
	return s.video, s.errText(s.videoErr)
}

// Start begins a batch; progress arrives as events. Returns the number of files.
func (s *Service) Start(req BatchRequest) (int, error) {
	s.mu.Lock()
	if s.running {
		s.mu.Unlock()
		return 0, errors.New(s.tr("err.busy"))
	}
	s.running = true
	ctx, cancel := context.WithCancel(s.ctx)
	s.cancel = cancel
	s.mu.Unlock()
	finish := func() {
		s.mu.Lock()
		s.running = false
		s.cancel = nil
		s.mu.Unlock()
		cancel()
	}

	cfg, _ := config.Load()
	out := cfg.Output
	if req.Output != nil {
		out = *req.Output
	}
	if out.Mode == config.OutputFolder && out.Folder == "" {
		finish()
		return 0, errors.New(s.tr("err.folder"))
	}
	p := pipeline.Plan{
		Inputs: req.Paths, Recursive: cfg.Recursive, Options: cfg.Options, Output: out, Workers: cfg.Workers,
		Source: "app", CopySkipped: out.Mode == config.OutputFolder,
	}
	switch req.Mode {
	case "heic":
		p.Heic = true
	case "videos":
		vp, verr := s.videoProcessor()
		if vp == nil {
			finish()
			return 0, errors.New(verr)
		}
		p.Videos, p.Video = true, vp
	default:
		p.Photos, p.Heic = true, true
	}
	items, err := pipeline.Scan(ctx, p)
	if err != nil {
		finish()
		return 0, err
	}
	if len(items) == 0 {
		finish()
		return 0, nil
	}
	go func() {
		defer finish()
		em := newEmitter(s.ctx)
		sum := pipeline.Run(ctx, p, items, s.st, em.emit)
		em.close()
		if cfg.Notifications && sum.OK+sum.Failed > 0 && sum.Elapsed > 5*time.Second {
			notify.Send("Diet Lumina", pipeline.LocalSummary(sum, s.language()))
		}
	}()
	return len(items), nil
}

// Cancel stops the running batch.
func (s *Service) Cancel() {
	s.mu.Lock()
	defer s.mu.Unlock()
	if s.cancel != nil {
		s.cancel()
	}
}

// FileView is a compact event for the UI.
type FileView struct {
	Path    string  `json:"path"`
	Dst     string  `json:"dst"`
	Status  int     `json:"status"`
	Skip    int     `json:"skip"`
	In      int64   `json:"in"`
	Out     int64   `json:"out"`
	Score   float32 `json:"score"`
	Message string  `json:"message"`
	Format  string  `json:"format"`
}

// emitter batches file events to at most ~30 UI updates per second.
type emitter struct {
	ctx   context.Context
	mu    sync.Mutex
	files []FileView
	prog  map[string]float64
	done  chan struct{}
	wg    sync.WaitGroup
}

func newEmitter(ctx context.Context) *emitter {
	e := &emitter{ctx: ctx, prog: map[string]float64{}, done: make(chan struct{})}
	e.wg.Add(1)
	go func() {
		defer e.wg.Done()
		t := time.NewTicker(33 * time.Millisecond)
		defer t.Stop()
		for {
			select {
			case <-t.C:
				e.flush()
			case <-e.done:
				e.flush()
				return
			}
		}
	}()
	return e
}

func (e *emitter) emit(ev pipeline.Event) {
	switch ev.Kind {
	case pipeline.EventStarted:
		wr.EventsEmit(e.ctx, "batch:start", ev.Total)
	case pipeline.EventProgress:
		e.mu.Lock()
		e.prog[ev.Item.Path] = ev.Fraction
		e.mu.Unlock()
	case pipeline.EventFileDone:
		r := ev.Result
		msg := r.Message
		if ev.Err != "" {
			msg = ev.Err
		}
		f := FileView{Path: ev.Item.Path, Dst: ev.Dst, Status: int(r.Status), Skip: int(r.SkipReason), In: r.InBytes,
			Out: r.OutBytes, Score: r.Score, Message: msg, Format: ev.Item.Format.String()}
		if ev.Item.Kind == pipeline.KindVideo {
			f.Format = "video"
		}
		if r.Status != engine.StatusOK {
			f.Out = r.InBytes
		}
		e.mu.Lock()
		e.files = append(e.files, f)
		delete(e.prog, ev.Item.Path)
		e.mu.Unlock()
	case pipeline.EventFinished:
		e.close()
		wr.EventsEmit(e.ctx, "batch:done", ev.Summary)
	}
}

func (e *emitter) flush() {
	e.mu.Lock()
	files := e.files
	e.files = nil
	var prog map[string]float64
	if len(e.prog) > 0 {
		prog = make(map[string]float64, len(e.prog))
		for k, v := range e.prog {
			prog[k] = v
		}
	}
	e.mu.Unlock()
	if len(files) > 0 {
		wr.EventsEmit(e.ctx, "batch:files", files)
	}
	if prog != nil {
		wr.EventsEmit(e.ctx, "batch:progress", prog)
	}
}

func (e *emitter) close() {
	select {
	case <-e.done:
		return
	default:
		close(e.done)
	}
	e.wg.Wait()
}

// ---- Stats / log -------------------------------------------------------------

type StatsView struct {
	App   store.Stats `json:"app"`
	Agent store.Stats `json:"agent"`
	Today store.Stats `json:"today"`
}

func (s *Service) Stats() StatsView {
	v := StatsView{App: s.st.Totals(), Today: s.st.Day(time.Now().Format("2006-01-02"))}
	if c, err := ipc.Dial(config.Path("agent.json")); err == nil {
		if st, err := c.Status(); err == nil {
			v.Agent = st.Totals
		}
	}
	return v
}

func (s *Service) Recent(n int) []store.LogEntry { return s.st.Recent(n, "") }

// ExportLog saves recent history as a text file chosen by the user.
func (s *Service) ExportLog() (string, error) {
	path, err := wr.SaveFileDialog(s.ctx, wr.SaveDialogOptions{DefaultFilename: "dietlumina-log.txt"})
	if err != nil || path == "" {
		return "", err
	}
	var b strings.Builder
	fmt.Fprintf(&b, "Diet Lumina %s — engine %s — %s/%s\n\n", appVersion, engine.Version(), runtime.GOOS, runtime.GOARCH)
	for _, e := range s.st.Recent(1000, "") {
		fmt.Fprintf(&b, "%s\t%s\tstatus=%d skip=%d\t%d -> %d\t%s\t%s\n", e.Time.Format(time.RFC3339), e.Source,
			e.Status, e.Skip, e.BytesIn, e.BytesOut, e.Path, e.Message)
	}
	return path, os.WriteFile(path, []byte(b.String()), 0o644)
}

// ---- Info -------------------------------------------------------------------

type InfoView struct {
	Version    string `json:"version"`
	Engine     string `json:"engine"`
	OS         string `json:"os"`
	VideoReady bool   `json:"videoReady"`
	VideoError string `json:"videoError"`
	Encoder    string `json:"encoder"`
	ConfigDir  string `json:"configDir"`
}

func (s *Service) Info() InfoView {
	vp, verr := s.videoProcessor()
	dir, _ := config.Dir()
	v := InfoView{Version: appVersion, Engine: engine.Version(), OS: runtime.GOOS + "/" + runtime.GOARCH,
		VideoReady: vp != nil, VideoError: verr, ConfigDir: dir}
	if p, ok := vp.(*video.Processor); ok {
		v.Encoder = p.Encoder.Name
	}
	return v
}

// ---- Agent ------------------------------------------------------------------

type AgentView struct {
	Installed bool        `json:"installed"`
	Running   bool        `json:"running"`
	Status    *ipc.Status `json:"status,omitempty"`
	Error     string      `json:"error,omitempty"`
}

func agentPath() string {
	name := "dlumina-agent"
	if runtime.GOOS == "windows" {
		name += ".exe"
	}
	exe, _ := os.Executable()
	p := filepath.Join(filepath.Dir(exe), name)
	if _, err := os.Stat(p); err == nil {
		return p
	}
	if lp, err := exec.LookPath(name); err == nil {
		return lp
	}
	return p
}

func (s *Service) AgentStatus() AgentView {
	v := AgentView{Installed: autostart.Enabled()}
	if c, err := ipc.Dial(config.Path("agent.json")); err == nil {
		v.Running = true
		if st, err := c.Status(); err == nil {
			v.Status = &st
		}
	}
	return v
}

// SetAgent enables/disables background automations (login item + process).
func (s *Service) SetAgent(enabled bool) AgentView {
	ep := config.Path("agent.json")
	if !enabled {
		_ = autostart.Disable()
		if c, err := ipc.Dial(ep); err == nil {
			_ = c.Quit()
		}
		time.Sleep(300 * time.Millisecond)
		return s.AgentStatus()
	}
	p := agentPath()
	if _, err := os.Stat(p); err != nil {
		return AgentView{Error: s.tr("err.noAgent", p)}
	}
	if err := autostart.Enable(p); err != nil {
		return AgentView{Error: err.Error()}
	}
	for i := 0; i < 10; i++ {
		if _, err := ipc.Dial(ep); err == nil {
			return s.AgentStatus()
		}
		if i == 2 { // launchd did not start it (or other OS): start directly
			cmd := exec.Command(p)
			detach(cmd)
			if err := cmd.Start(); err != nil {
				return AgentView{Installed: true, Error: err.Error()}
			}
			_ = cmd.Process.Release()
		}
		time.Sleep(300 * time.Millisecond)
	}
	v := s.AgentStatus()
	if !v.Running {
		v.Error = s.tr("err.agentStart")
	}
	return v
}

func (s *Service) PauseAgent(p bool) AgentView {
	if c, err := ipc.Dial(config.Path("agent.json")); err == nil {
		if p {
			_ = c.Pause()
		} else {
			_ = c.Resume()
		}
	}
	return s.AgentStatus()
}
