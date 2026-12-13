package i18n

import (
	"os/exec"
	"strings"
)

// systemLanguages returns the preferred languages from System Settings, then the
// environment (apps started from Finder usually have no LANG).
func systemLanguages() []string {
	var out []string
	if b, err := exec.Command("defaults", "read", "-g", "AppleLanguages").Output(); err == nil {
		// Output looks like: (\n    "it-IT",\n    "en-IT"\n)
		for _, line := range strings.Split(string(b), "\n") {
			if l := strings.Trim(strings.TrimSpace(line), `(),"`); l != "" {
				out = append(out, l)
			}
		}
	}
	return append(out, envLanguages()...)
}
