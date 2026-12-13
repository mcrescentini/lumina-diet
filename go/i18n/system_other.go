//go:build !darwin && !windows

package i18n

// systemLanguages reads LANGUAGE, LC_ALL, LC_MESSAGES and LANG.
func systemLanguages() []string { return envLanguages() }
