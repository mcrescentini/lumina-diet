import it from '../locales/it.json'
import en from '../locales/en.json'

type Dict = Record<string, string>
const dicts: Record<string, Dict> = { it, en }

export const i18n = $state({ lang: detect() })

function detect(): string {
  const l = (navigator.language || 'en').slice(0, 2).toLowerCase()
  return l in dicts ? l : 'en'
}

export function setLanguage(pref: string) {
  i18n.lang = pref && pref in dicts ? pref : detect()
  document.documentElement.lang = i18n.lang
}

export function t(key: string, params?: Record<string, string | number>): string {
  let s = dicts[i18n.lang]?.[key] ?? dicts.en[key] ?? key
  if (params) for (const [k, v] of Object.entries(params)) s = s.replaceAll(`{${k}}`, String(v))
  return s
}
