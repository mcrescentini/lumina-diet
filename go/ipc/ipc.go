// Package ipc connects the app/CLI to the background agent over HTTP on the
// loopback interface, authenticated by a random token stored in a file only the
// current user can read.
package ipc

import (
	"context"
	"crypto/rand"
	"crypto/subtle"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"net"
	"net/http"
	"os"
	"path/filepath"
	"strconv"
	"time"

	"dietlumina/go/store"
)

// Endpoint is written by the agent so clients can find it.
type Endpoint struct {
	Port    int    `json:"port"`
	Token   string `json:"token"`
	PID     int    `json:"pid"`
	Version string `json:"version"`
}

// AutoStatus is the live state of one automation.
type AutoStatus struct {
	ID        string    `json:"id"`
	Name      string    `json:"name"`
	Active    bool      `json:"active"`
	Busy      bool      `json:"busy"`
	LastError string    `json:"lastError,omitempty"`
	LastFile  string    `json:"lastFile,omitempty"`
	LastRun   time.Time `json:"lastRun,omitempty"`
	Saved     int64     `json:"saved"`
	Files     int64     `json:"files"`
}

// Status is returned by GET /status.
type Status struct {
	Version     string       `json:"version"`
	Paused      bool         `json:"paused"`
	Automations []AutoStatus `json:"automations"`
	Totals      store.Stats  `json:"totals"`
	VideoReady  bool         `json:"videoReady"`
	VideoError  string       `json:"videoError,omitempty"`
}

// Handler is implemented by the agent.
type Handler interface {
	Status() Status
	Recent(n int) []store.LogEntry
	Reload() error
	SetPaused(bool)
	Quit()
}

// Serve starts the server and writes the endpoint file. It returns when ctx ends.
func Serve(ctx context.Context, h Handler, endpointFile, version string) error {
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		return err
	}
	tok := make([]byte, 24)
	if _, err := rand.Read(tok); err != nil {
		return err
	}
	ep := Endpoint{Port: ln.Addr().(*net.TCPAddr).Port, Token: hex.EncodeToString(tok), PID: os.Getpid(), Version: version}
	if err := writeEndpoint(endpointFile, ep); err != nil {
		ln.Close()
		return err
	}
	defer os.Remove(endpointFile)

	mux := http.NewServeMux()
	reply := func(w http.ResponseWriter, v any, err error) {
		if err != nil {
			http.Error(w, err.Error(), http.StatusInternalServerError)
			return
		}
		w.Header().Set("Content-Type", "application/json")
		_ = json.NewEncoder(w).Encode(v)
	}
	mux.HandleFunc("GET /status", func(w http.ResponseWriter, r *http.Request) { reply(w, h.Status(), nil) })
	mux.HandleFunc("GET /recent", func(w http.ResponseWriter, r *http.Request) {
		n, _ := strconv.Atoi(r.URL.Query().Get("n"))
		if n <= 0 || n > 1000 {
			n = 100
		}
		reply(w, h.Recent(n), nil)
	})
	mux.HandleFunc("POST /reload", func(w http.ResponseWriter, r *http.Request) { reply(w, map[string]bool{"ok": true}, h.Reload()) })
	mux.HandleFunc("POST /pause", func(w http.ResponseWriter, r *http.Request) { h.SetPaused(true); reply(w, h.Status(), nil) })
	mux.HandleFunc("POST /resume", func(w http.ResponseWriter, r *http.Request) { h.SetPaused(false); reply(w, h.Status(), nil) })
	mux.HandleFunc("POST /quit", func(w http.ResponseWriter, r *http.Request) {
		reply(w, map[string]bool{"ok": true}, nil)
		go h.Quit()
	})
	auth := http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		// Reject browsers (DNS rebinding / CSRF): require the token and no Origin.
		if r.Header.Get("Origin") != "" ||
			subtle.ConstantTimeCompare([]byte(r.Header.Get("Authorization")), []byte("Bearer "+ep.Token)) != 1 {
			http.Error(w, "unauthorized", http.StatusUnauthorized)
			return
		}
		mux.ServeHTTP(w, r)
	})
	srv := &http.Server{Handler: auth, ReadHeaderTimeout: 5 * time.Second}
	go func() {
		<-ctx.Done()
		sctx, cancel := context.WithTimeout(context.Background(), 2*time.Second)
		defer cancel()
		_ = srv.Shutdown(sctx)
	}()
	if err := srv.Serve(ln); !errors.Is(err, http.ErrServerClosed) {
		return err
	}
	return nil
}

func writeEndpoint(path string, ep Endpoint) error {
	if err := os.MkdirAll(filepath.Dir(path), 0o700); err != nil {
		return err
	}
	b, _ := json.Marshal(ep)
	tmp := path + ".tmp"
	if err := os.WriteFile(tmp, b, 0o600); err != nil {
		return err
	}
	return os.Rename(tmp, path)
}

// Client talks to a running agent.
type Client struct {
	ep  Endpoint
	hc  *http.Client
	url string
}

// ErrNotRunning means no agent answered.
var ErrNotRunning = errors.New("agent not running")

// Dial reads the endpoint file and checks the agent answers.
func Dial(endpointFile string) (*Client, error) {
	b, err := os.ReadFile(endpointFile)
	if err != nil {
		return nil, ErrNotRunning
	}
	var ep Endpoint
	if json.Unmarshal(b, &ep) != nil || ep.Port == 0 {
		return nil, ErrNotRunning
	}
	c := &Client{ep: ep, hc: &http.Client{Timeout: 5 * time.Second}, url: fmt.Sprintf("http://127.0.0.1:%d", ep.Port)}
	if _, err := c.Status(); err != nil {
		return nil, ErrNotRunning
	}
	return c, nil
}

func (c *Client) do(method, path string, out any) error {
	req, _ := http.NewRequest(method, c.url+path, nil)
	req.Header.Set("Authorization", "Bearer "+c.ep.Token)
	resp, err := c.hc.Do(req)
	if err != nil {
		return err
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusOK {
		return fmt.Errorf("agent: %s", resp.Status)
	}
	if out != nil {
		return json.NewDecoder(resp.Body).Decode(out)
	}
	return nil
}

func (c *Client) Status() (Status, error) {
	var s Status
	return s, c.do("GET", "/status", &s)
}

func (c *Client) Recent(n int) ([]store.LogEntry, error) {
	var r []store.LogEntry
	return r, c.do("GET", "/recent?n="+strconv.Itoa(n), &r)
}

func (c *Client) Reload() error { return c.do("POST", "/reload", nil) }
func (c *Client) Pause() error  { return c.do("POST", "/pause", nil) }
func (c *Client) Resume() error { return c.do("POST", "/resume", nil) }
func (c *Client) Quit() error   { return c.do("POST", "/quit", nil) }
