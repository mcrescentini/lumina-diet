// Package i18n translates the few strings the Go side shows directly (native menus,
// notifications, dialogs, errors). The UI has its own catalogs in app/frontend/src/locales.
package i18n

import (
	"fmt"
	"os"
	"strings"
)

var catalogs = map[string]map[string]string{
	"en": {
		"menu.about":       "About Diet Lumina",
		"menu.settings…":   "Settings…",
		"menu.settings":    "Settings",
		"menu.hide":        "Hide Diet Lumina",
		"menu.quitApp":     "Quit Diet Lumina",
		"menu.quit":        "Quit",
		"menu.file":        "File",
		"menu.open":        "Open…",
		"menu.view":        "View",
		"menu.optimize":    "Optimize",
		"menu.automations": "Automations",
		"menu.stats":       "Statistics",
		"menu.help":        "Help",
		"tagline":          "Lighter photos and videos, same look.",
		"filter.media":     "Images and videos",
		"summary":          "%d optimized, %d skipped, %d failed — saved %s (%.0f%%)",
		"err.busy":         "A batch is already running.",
		"err.folder":       "Choose the destination folder first.",
		"err.noFFmpeg":     "ffmpeg not found: install it or place it next to Diet Lumina.",
		"err.noEncoder":    "ffmpeg has no hardware or system HEVC encoder.",
		"err.noAgent":      "Background program not found: %s",
		"err.agentStart":   "The background program did not start; see logs/agent.log.",
	},
	"it": {
		"menu.about":       "Informazioni su Diet Lumina",
		"menu.settings…":   "Impostazioni…",
		"menu.settings":    "Impostazioni",
		"menu.hide":        "Nascondi Diet Lumina",
		"menu.quitApp":     "Esci da Diet Lumina",
		"menu.quit":        "Esci",
		"menu.file":        "File",
		"menu.open":        "Apri…",
		"menu.view":        "Vista",
		"menu.optimize":    "Ottimizza",
		"menu.automations": "Automazioni",
		"menu.stats":       "Statistiche",
		"menu.help":        "Aiuto",
		"tagline":          "Foto e video più leggeri, stesso aspetto.",
		"filter.media":     "Immagini e video",
		"summary":          "%d ottimizzati, %d saltati, %d non riusciti — risparmiati %s (%.0f%%)",
		"err.busy":         "È già in corso un'elaborazione.",
		"err.folder":       "Scegli prima la cartella di destinazione.",
		"err.noFFmpeg":     "ffmpeg non trovato: installalo o mettilo accanto a Diet Lumina.",
		"err.noEncoder":    "ffmpeg non ha un codificatore HEVC hardware o di sistema.",
		"err.noAgent":      "Programma in background non trovato: %s",
		"err.agentStart":   "Il programma in background non è partito; vedi logs/agent.log.",
	},
}

// Resolve turns the "language" setting ("", "it", "en") into a supported language,
// falling back to the system language and then to English.
func Resolve(pref string) string {
	if _, ok := catalogs[pref]; ok {
		return pref
	}
	return System()
}

// System is the operating system's UI language when supported, otherwise "en".
func System() string {
	for _, tag := range systemLanguages() {
		if l := base(tag); l != "" {
			if _, ok := catalogs[l]; ok {
				return l
			}
		}
	}
	return "en"
}

// T returns the translation of key in lang, formatted with args when given.
func T(lang, key string, args ...any) string {
	s, ok := catalogs[lang][key]
	if !ok {
		s, ok = catalogs["en"][key]
	}
	if !ok {
		s = key
	}
	if len(args) > 0 {
		return fmt.Sprintf(s, args...)
	}
	return s
}

// base extracts the language from tags like "it_IT.UTF-8", "it-IT" or "en".
func base(tag string) string {
	tag = strings.ToLower(strings.TrimSpace(tag))
	if i := strings.IndexAny(tag, "_-.@"); i >= 0 {
		tag = tag[:i]
	}
	if tag == "c" || tag == "posix" {
		return ""
	}
	return tag
}

// envLanguages reads the POSIX locale variables in priority order.
func envLanguages() []string {
	var out []string
	if v := os.Getenv("LANGUAGE"); v != "" {
		out = append(out, strings.Split(v, ":")...)
	}
	for _, k := range []string{"LC_ALL", "LC_MESSAGES", "LANG"} {
		if v := os.Getenv(k); v != "" {
			out = append(out, v)
		}
	}
	return out
}
