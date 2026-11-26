// Command dlumina is the Diet Lumina command-line tool.
package main

import (
	"flag"
	"fmt"
	"os"

	"dietlumina/go/engine"
)

const appVersion = "0.1.0"

func main() {
	showVersion := flag.Bool("version", false, "print version and exit")
	flag.Parse()

	if *showVersion {
		fmt.Printf("dlumina %s (engine %s)\n", appVersion, engine.Version())
		return
	}
	fmt.Fprintln(os.Stderr, "usage: dlumina --version  (more commands coming in Phase 5)")
	os.Exit(2)
}
