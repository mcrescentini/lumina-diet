// Diet Lumina desktop app (Wails).
package main

import (
	"embed"
	"log"
	"runtime"

	"github.com/wailsapp/wails/v2"
	"github.com/wailsapp/wails/v2/pkg/menu"
	"github.com/wailsapp/wails/v2/pkg/menu/keys"
	"github.com/wailsapp/wails/v2/pkg/options"
	"github.com/wailsapp/wails/v2/pkg/options/assetserver"
	"github.com/wailsapp/wails/v2/pkg/options/linux"
	"github.com/wailsapp/wails/v2/pkg/options/mac"
	"github.com/wailsapp/wails/v2/pkg/options/windows"
	wr "github.com/wailsapp/wails/v2/pkg/runtime"
)

const appVersion = "0.9.0"

//go:embed all:frontend/dist
var assets embed.FS

//go:embed build/appicon.png
var icon []byte

func main() {
	svc := NewService()
	nav := func(page string) func(*menu.CallbackData) {
		return func(*menu.CallbackData) { wr.EventsEmit(svc.ctx, "nav", page) }
	}
	m := menu.NewMenu()
	if runtime.GOOS == "darwin" {
		app := m.AddSubmenu("Diet Lumina")
		app.AddText("About Diet Lumina", nil, nav("about"))
		app.AddSeparator()
		app.AddText("Settings…", keys.CmdOrCtrl(","), nav("settings"))
		app.AddSeparator()
		app.AddText("Hide Diet Lumina", keys.CmdOrCtrl("h"), func(*menu.CallbackData) { wr.Hide(svc.ctx) })
		app.AddText("Quit Diet Lumina", keys.CmdOrCtrl("q"), func(*menu.CallbackData) { wr.Quit(svc.ctx) })
	}
	file := m.AddSubmenu("File")
	file.AddText("Open…", keys.CmdOrCtrl("o"), func(*menu.CallbackData) { wr.EventsEmit(svc.ctx, "open") })
	if runtime.GOOS != "darwin" {
		file.AddText("Settings", keys.CmdOrCtrl(","), nav("settings"))
		file.AddSeparator()
		file.AddText("Quit", keys.CmdOrCtrl("q"), func(*menu.CallbackData) { wr.Quit(svc.ctx) })
	}
	if runtime.GOOS == "darwin" {
		m.Append(menu.EditMenu())
		m.Append(menu.WindowMenu())
	}
	view := m.AddSubmenu("View")
	view.AddText("Optimize", keys.CmdOrCtrl("1"), nav("main"))
	view.AddText("Automations", keys.CmdOrCtrl("2"), nav("automations"))
	view.AddText("Statistics", keys.CmdOrCtrl("3"), nav("stats"))
	help := m.AddSubmenu("Help")
	help.AddText("About Diet Lumina", nil, nav("about"))

	err := wails.Run(&options.App{
		Title:     "Diet Lumina",
		Width:     920,
		Height:    640,
		MinWidth:  760,
		MinHeight: 540,
		Menu:      m,
		AssetServer: &assetserver.Options{
			Assets: assets,
		},
		BackgroundColour: &options.RGBA{R: 22, G: 24, B: 28, A: 255},
		OnStartup:        svc.startup,
		OnShutdown:       svc.shutdown,
		DragAndDrop:      &options.DragAndDrop{EnableFileDrop: true, DisableWebViewDrop: true},
		SingleInstanceLock: &options.SingleInstanceLock{
			UniqueId: "app.dietlumina.desktop",
			OnSecondInstanceLaunch: func(d options.SecondInstanceData) {
				wr.WindowUnminimise(svc.ctx)
				wr.WindowShow(svc.ctx)
				var paths []string
				for _, a := range d.Args {
					if len(a) > 0 && a[0] != '-' {
						paths = append(paths, a)
					}
				}
				if len(paths) > 0 {
					svc.emitDrop(paths)
				}
			},
		},
		Bind: []interface{}{svc},
		Mac: &mac.Options{
			TitleBar:   mac.TitleBarHiddenInset(),
			Appearance: mac.DefaultAppearance,
			About:      &mac.AboutInfo{Title: "Diet Lumina", Message: "Lighter photos and videos, same look.", Icon: icon},
			OnFileOpen: svc.openFiles,
		},
		Windows: &windows.Options{Theme: windows.SystemDefault},
		Linux:   &linux.Options{Icon: icon, ProgramName: "Diet Lumina"},
	})
	if err != nil {
		log.Fatal(err)
	}
}
