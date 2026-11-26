// Formatting helpers (pure, unit-tested).

export function bytes(n: number, lang = 'en'): string {
  const neg = n < 0
  let v = Math.abs(n)
  const units = ['B', 'KB', 'MB', 'GB', 'TB']
  let i = 0
  while (v >= 1000 && i < units.length - 1) {
    v /= 1000
    i++
  }
  const digits = i === 0 ? 0 : v < 10 ? 2 : v < 100 ? 1 : 0
  const s = v.toLocaleString(lang, { minimumFractionDigits: digits, maximumFractionDigits: digits })
  return (neg ? '−' : '') + s + ' ' + units[i]
}

export function percent(saved: number, total: number, lang = 'en'): string {
  if (total <= 0) return '0%'
  return Math.round((100 * saved) / total).toLocaleString(lang) + '%'
}

export function basename(p: string): string {
  const i = Math.max(p.lastIndexOf('/'), p.lastIndexOf('\\'))
  return i >= 0 ? p.slice(i + 1) : p
}

export function dirname(p: string): string {
  const i = Math.max(p.lastIndexOf('/'), p.lastIndexOf('\\'))
  return i > 0 ? p.slice(0, i) : p
}

// Shortens long paths in the middle: "/Users/a/…/Photos/x.jpg".
export function shortPath(p: string, max = 48): string {
  if (p.length <= max) return p
  const keep = Math.floor((max - 1) / 2)
  return p.slice(0, keep) + '…' + p.slice(p.length - keep)
}
