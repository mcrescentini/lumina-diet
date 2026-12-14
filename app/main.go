// Diet Lumina desktop app (Wails).
package main

import (
	"embed"
	"log"
	"runtime"

	"dietlumina/go/config"
	"dietlumina/go/i18n"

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

const appVersion = "0.9.1"

//go:embed all:frontend/dist
var assets embed.FS

//go:embed build/appicon.png
var icon []byte

// buildMenu creates the native menu bar in the given language.
func buildMenu(svc *Service, lang string) *menu.Menu {
	tr := func(key string) string { return i18n.T(lang, key) }
	nav := func(page string) func(*menu.CallbackData) {
		return func(*menu.CallbackData) { wr.EventsEmit(svc.ctx, "nav", page) }
	}
	m := menu.NewMenu()
	if runtime.GOOS == "darwin" {
		app := m.AddSubmenu("Diet Lumina")
		app.AddText(tr("menu.about"), nil, nav("about"))
		app.AddSeparator()
		app.AddText(tr("menu.settings…"), keys.CmdOrCtrl(","), nav("settings"))
		app.AddSeparator()
		app.AddText(tr("menu.hide"), keys.CmdOrCtrl("h"), func(*menu.CallbackData) { wr.Hide(svc.ctx) })
		app.AddText(tr("menu.quitApp"), keys.CmdOrCtrl("q"), func(*menu.CallbackData) { wr.Quit(svc.ctx) })
	}
	file := m.AddSubmenu(tr("menu.file"))
	file.AddText(tr("menu.open"), keys.CmdOrCtrl("o"), func(*menu.CallbackData) { wr.EventsEmit(svc.ctx, "open") })
	if runtime.GOOS != "darwin" {
		file.AddText(tr("menu.settings"), keys.CmdOrCtrl(","), nav("settings"))
		file.AddSeparator()
		file.AddText(tr("menu.quit"), keys.CmdOrCtrl("q"), func(*menu.CallbackData) { wr.Quit(svc.ctx) })
	}
	if runtime.GOOS == "darwin" {
		m.Append(menu.EditMenu())
		m.Append(menu.WindowMenu())
	}
	view := m.AddSubmenu(tr("menu.view"))
	view.AddText(tr("menu.optimize"), keys.CmdOrCtrl("1"), nav("main"))
	view.AddText(tr("menu.automations"), keys.CmdOrCtrl("2"), nav("automations"))
	view.AddText(tr("menu.stats"), keys.CmdOrCtrl("3"), nav("stats"))
	help := m.AddSubmenu(tr("menu.help"))
	help.AddText(tr("menu.about"), nil, nav("about"))
	return m
}

func main() {
	svc := NewService()
	cfg, _ := config.Load()
	svc.lang = i18n.Resolve(cfg.Language)
	svc.menu = func(lang string) *menu.Menu { return buildMenu(svc, lang) }

	err := wails.Run(&options.App{
		Title:     "Diet Lumina",
		Width:     920,
		Height:    640,
		MinWidth:  760,
		MinHeight: 540,
		Menu:      buildMenu(svc, svc.lang),
		AssetServer: &assetserver.Options{
			Assets: assets,
		},
		BackgroundColour: &options.RGBA{R: 14, G: 21, B: 27, A: 255},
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
			About:      &mac.AboutInfo{Title: "Diet Lumina", Message: i18n.T(svc.lang, "tagline"), Icon: icon},
			OnFileOpen: svc.openFiles,
		},
		Windows: &windows.Options{Theme: windows.SystemDefault},
		Linux:   &linux.Options{Icon: icon, ProgramName: "Diet Lumina"},
	})
	if err != nil {
		log.Fatal(err)
	}
}
