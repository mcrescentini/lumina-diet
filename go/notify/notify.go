// Package notify shows desktop notifications without extra dependencies.
package notify

import (
	"os/exec"
	"runtime"
	"strings"
)

// Send shows a notification; failures are ignored.
func Send(title, body string) {
	switch runtime.GOOS {
	case "darwin":
		esc := func(s string) string { return strings.NewReplacer(`\`, `\\`, `"`, `\"`).Replace(s) }
		_ = exec.Command("osascript", "-e",
			`display notification "`+esc(body)+`" with title "`+esc(title)+`"`).Run()
	case "linux":
		_ = exec.Command("notify-send", "--app-name=Diet Lumina", title, body).Run()
	case "windows":
		ps := `[Windows.UI.Notifications.ToastNotificationManager, Windows.UI.Notifications, ContentType = WindowsRuntime] > $null;` +
			`$t = [Windows.UI.Notifications.ToastNotificationManager]::GetTemplateContent([Windows.UI.Notifications.ToastTemplateType]::ToastText02);` +
			`$x = $t.GetElementsByTagName('text'); $x.Item(0).AppendChild($t.CreateTextNode($env:DL_T)) > $null;` +
			`$x.Item(1).AppendChild($t.CreateTextNode($env:DL_B)) > $null;` +
			`[Windows.UI.Notifications.ToastNotificationManager]::CreateToastNotifier('Diet Lumina').Show([Windows.UI.Notifications.ToastNotification]::new($t))`
		cmd := exec.Command("powershell", "-NoProfile", "-WindowStyle", "Hidden", "-Command", ps)
		cmd.Env = append(cmd.Environ(), "DL_T="+title, "DL_B="+body)
		_ = cmd.Run()
	}
}
