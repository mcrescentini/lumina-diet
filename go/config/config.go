// Package config holds user settings and automation rules shared by the app,
// the background agent and the CLI.
package config

import (
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"time"

	"dietlumina/go/engine"
)

// AppName is used for directories.
const AppName = "DietLumina"

// OutputMode decides where results go.
type OutputMode string

const (
	OutputReplace OutputMode = "replace" // originals go to the Trash
	OutputFolder  OutputMode = "folder"  // results in another folder
	OutputSuffix  OutputMode = "suffix"  // next to the original, with a suffix
)

// Output settings.
type Output struct {
	Mode          OutputMode `json:"mode"`
	Folder        string     `json:"folder,omitempty"`
	Suffix        string     `json:"suffix,omitempty"`
	KeepStructure bool       `json:"keepStructure"`
	Conflict      int        `json:"conflict"` // fsutil.ConflictPolicy
	// HEIC conversion: what to do with the original .heic ("keep" or "trash").
	HeicOriginal string `json:"heicOriginal"`
	// Extension for converted HEIC files (".jpg" or ".jpeg").
	JpegExt string `json:"jpegExt"`
}

// Automation is a watched folder rule.
type Automation struct {
	ID        string         `json:"id"`
	Name      string         `json:"name"`
	Folder    string         `json:"folder"`
	Recursive bool           `json:"recursive"`
	Enabled   bool           `json:"enabled"`
	Photos    bool           `json:"photos"` // JPEG
	Heic      bool           `json:"heic"`
	Videos    bool           `json:"videos"`
	Options   engine.Options `json:"options"`
	Output    Output         `json:"output"`
	Created   time.Time      `json:"created"`
}

// Settings are the persisted preferences.
type Settings struct {
	Version       int            `json:"version"`
	Options       engine.Options `json:"options"`
	Output        Output         `json:"output"`
	Recursive     bool           `json:"recursive"`
	Workers       int            `json:"workers"` // 0 = auto
	Notifications bool           `json:"notifications"`
	Sound         bool           `json:"sound"`
	Language      string         `json:"language"` // "", "it", "en"
	Theme         string         `json:"theme"`    // "system", "dark", "light"
	VideoEnabled  bool           `json:"videoEnabled"`
	Automations   []Automation   `json:"automations"`
}

// Defaults returns the default settings.
func Defaults() Settings {
	return Settings{
		Version:       1,
		Options:       engine.DefaultOptions(),
		Output:        Output{Mode: OutputFolder, Suffix: "_dl", KeepStructure: true, HeicOriginal: "keep", JpegExt: ".jpg"},
		Recursive:     true,
		Notifications: true,
		Sound:         true,
		Theme:         "system",
		VideoEnabled:  true,
	}
}

// Dir returns the per-user configuration directory.
func Dir() (string, error) {
	if d := os.Getenv("DLUMINA_CONFIG_DIR"); d != "" {
		return d, nil
	}
	base, err := os.UserConfigDir()
	if err != nil {
		return "", err
	}
	return filepath.Join(base, AppName), nil
}

// Path joins a name inside the configuration directory.
func Path(name string) string {
	d, err := Dir()
	if err != nil {
		d = "."
	}
	return filepath.Join(d, name)
}

// Load reads settings, falling back to defaults for missing values.
func Load() (Settings, error) {
	s := Defaults()
	b, err := os.ReadFile(Path("settings.json"))
	if errors.Is(err, os.ErrNotExist) {
		return s, nil
	}
	if err != nil {
		return s, err
	}
	if err := json.Unmarshal(b, &s); err != nil {
		return Defaults(), fmt.Errorf("settings.json is invalid, using defaults: %w", err)
	}
	return s, s.Validate()
}

// Save writes settings atomically.
func Save(s Settings) error {
	if err := s.Validate(); err != nil {
		return err
	}
	dir, err := Dir()
	if err != nil {
		return err
	}
	if err := os.MkdirAll(dir, 0o700); err != nil {
		return err
	}
	b, err := json.MarshalIndent(s, "", "  ")
	if err != nil {
		return err
	}
	tmp := filepath.Join(dir, ".settings.json.tmp")
	if err := os.WriteFile(tmp, b, 0o600); err != nil {
		return err
	}
	return os.Rename(tmp, filepath.Join(dir, "settings.json"))
}

// Validate checks consistency.
func (s Settings) Validate() error {
	if err := s.Output.Validate(); err != nil {
		return err
	}
	for _, a := range s.Automations {
		if err := a.Validate(); err != nil {
			return fmt.Errorf("automation %q: %w", a.Name, err)
		}
	}
	return nil
}

// Validate checks output settings.
func (o Output) Validate() error {
	switch o.Mode {
	case OutputReplace, OutputSuffix:
		if o.Mode == OutputSuffix && strings.TrimSpace(o.Suffix) == "" {
			return errors.New("suffix must not be empty")
		}
	case OutputFolder:
		// Folder may be empty in global settings (asked at run time).
	default:
		return fmt.Errorf("unknown output mode %q", o.Mode)
	}
	return nil
}

// Validate checks an automation rule.
func (a Automation) Validate() error {
	if a.Folder == "" {
		return errors.New("folder is required")
	}
	if !a.Photos && !a.Heic && !a.Videos {
		return errors.New("select at least one file type")
	}
	if a.Output.Mode == OutputFolder {
		if a.Output.Folder == "" {
			return errors.New("output folder is required")
		}
		if within(a.Output.Folder, a.Folder) && a.Recursive {
			return errors.New("output folder cannot be inside a recursively watched folder")
		}
		if samePath(a.Output.Folder, a.Folder) {
			return errors.New("output folder must differ from the watched folder")
		}
	}
	return a.Output.Validate()
}

func samePath(a, b string) bool {
	ca, _ := filepath.Abs(a)
	cb, _ := filepath.Abs(b)
	if runtime.GOOS == "windows" || runtime.GOOS == "darwin" {
		return strings.EqualFold(ca, cb)
	}
	return ca == cb
}

func within(child, parent string) bool {
	c, _ := filepath.Abs(child)
	p, _ := filepath.Abs(parent)
	rel, err := filepath.Rel(p, c)
	return err == nil && rel != "." && !strings.HasPrefix(rel, "..")
}
