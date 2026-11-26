// Command dlumina-agent runs Diet Lumina automations in the background.
//
//	dlumina-agent            run (single instance)
//	dlumina-agent install    start at login
//	dlumina-agent uninstall  stop starting at login
//	dlumina-agent status     print the running agent's status
//	dlumina-agent stop       ask the running agent to quit
package main

import (
	"context"
	"encoding/json"
	"fmt"
	"io"
	"log"
	"os"
	"os/signal"
	"syscall"

	"gopkg.in/natefinch/lumberjack.v2"

	"dietlumina/go/agent"
	"dietlumina/go/autostart"
	"dietlumina/go/config"
	"dietlumina/go/ipc"
	"dietlumina/go/notify"
	"dietlumina/go/store"
)

const version = "0.9.0"

func main() {
	ep := config.Path("agent.json")
	if len(os.Args) > 1 {
		switch os.Args[1] {
		case "install":
			exe, err := os.Executable()
			check(err)
			check(autostart.Enable(exe))
			fmt.Println("Diet Lumina agent will start at login.")
			return
		case "uninstall":
			check(autostart.Disable())
			if c, err := ipc.Dial(ep); err == nil {
				_ = c.Quit()
			}
			fmt.Println("Diet Lumina agent removed from login items.")
			return
		case "status":
			c, err := ipc.Dial(ep)
			check(err)
			s, err := c.Status()
			check(err)
			b, _ := json.MarshalIndent(s, "", "  ")
			fmt.Println(string(b))
			return
		case "stop":
			c, err := ipc.Dial(ep)
			check(err)
			check(c.Quit())
			return
		case "version", "--version":
			fmt.Println("dlumina-agent", version)
			return
		default:
			fmt.Fprintln(os.Stderr, "usage: dlumina-agent [install|uninstall|status|stop|version]")
			os.Exit(2)
		}
	}
	if _, err := ipc.Dial(ep); err == nil {
		fmt.Fprintln(os.Stderr, "agent already running")
		return
	}
	logw := &lumberjack.Logger{Filename: config.Path("logs/agent.log"), MaxSize: 5, MaxBackups: 3}
	log.SetOutput(io.MultiWriter(os.Stderr, logw))

	st, err := store.Open(config.Path("state-agent.db"))
	check(err)
	defer st.Close()

	ctx, cancel := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer cancel()
	a := agent.New(version, st)
	if s, _ := config.Load(); s.Notifications {
		a.Notify = notify.Send
	}
	check(a.Start(ctx, cancel))
	log.Printf("agent %s started (pid %d)", version, os.Getpid())
	if err := ipc.Serve(ctx, a, ep, version); err != nil {
		log.Fatal(err)
	}
	log.Print("agent stopped")
}

func check(err error) {
	if err != nil {
		fmt.Fprintln(os.Stderr, "error:", err)
		os.Exit(1)
	}
}
