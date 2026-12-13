package i18n

import "golang.org/x/sys/windows"

// systemLanguages returns the user's preferred Windows display languages.
func systemLanguages() []string {
	langs, err := windows.GetUserPreferredUILanguages(windows.MUI_LANGUAGE_NAME)
	if err != nil {
		return envLanguages()
	}
	return append(langs, envLanguages()...)
}
