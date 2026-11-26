//go:build linux

package autostart

import (
	"fmt"
	"os"
	"path/filepath"
	"strings"
)

func desktopPath() string {
	dir := os.Getenv("XDG_CONFIG_HOME")
	if dir == "" {
		home, _ := os.UserHomeDir()
		dir = filepath.Join(home, ".config")
	}
	return filepath.Join(dir, "autostart", Label+".desktop")
}

func quote(s string) string {
	if !strings.ContainsAny(s, " \t\"'\\$`") {
		return s
	}
	r := strings.NewReplacer(`\`, `\\`, `"`, `\"`, "`", "\\`", `$`, `\$`)
	return `"` + r.Replace(s) + `"`
}

// Enable writes an XDG autostart entry.
func Enable(exe string, args ...string) error {
	parts := []string{quote(exe)}
	for _, a := range args {
		parts = append(parts, quote(a))
	}
	content := fmt.Sprintf("[Desktop Entry]\nType=Application\nName=Diet Lumina Agent\nExec=%s\nX-GNOME-Autostart-enabled=true\nNoDisplay=true\nTerminal=false\n",
		strings.Join(parts, " "))
	p := desktopPath()
	if err := os.MkdirAll(filepath.Dir(p), 0o755); err != nil {
		return err
	}
	return os.WriteFile(p, []byte(content), 0o644)
}

// Disable removes the entry.
func Disable() error {
	if err := os.Remove(desktopPath()); err != nil && !os.IsNotExist(err) {
		return err
	}
	return nil
}

// Enabled reports whether the entry exists.
func Enabled() bool { _, err := os.Stat(desktopPath()); return err == nil }
