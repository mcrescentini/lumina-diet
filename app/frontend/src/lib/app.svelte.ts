// Shared UI state.
import * as Svc from '../../wailsjs/go/main/Service'
import type { config } from '../../wailsjs/go/models'
import { setLanguage } from './i18n.svelte'

export type Page = 'main' | 'automations' | 'stats' | 'settings'
export type Mode = 'photos' | 'heic' | 'videos'

export const ui = $state({
  page: 'main' as Page,
  mode: 'photos' as Mode,
  settings: null as config.Settings | null,
  error: '' as string,
  about: false, // the About window is open
})

export async function loadSettings() {
  ui.settings = await Svc.GetSettings()
  applyAppearance()
}

export async function saveSettings() {
  if (!ui.settings) return
  await Svc.SaveSettings(ui.settings)
  applyAppearance()
}

const media = window.matchMedia('(prefers-color-scheme: light)')
media.addEventListener('change', () => applyAppearance())

export function applyAppearance() {
  const s = ui.settings
  if (!s) return
  setLanguage(s.language)
  const light = s.theme === 'light' || (s.theme === 'system' && media.matches)
  document.documentElement.dataset.theme = light ? 'light' : 'dark'
}

export function showError(e: unknown) {
  ui.error = e instanceof Error ? e.message : String(e)
  setTimeout(() => (ui.error = ''), 6000)
}
