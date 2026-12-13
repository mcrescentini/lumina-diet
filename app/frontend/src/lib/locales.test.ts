import { describe, expect, it } from 'vitest'
import en from '../locales/en.json'
import itDict from '../locales/it.json'

// Source of every component and module, to find the translation keys they use.
const sources = import.meta.glob(['../**/*.svelte', '../**/*.ts', '!../**/*.test.ts'], {
  query: '?raw',
  import: 'default',
  eager: true,
}) as Record<string, string>

describe('locales', () => {
  it('Italian and English have the same keys', () => {
    expect(Object.keys(itDict).sort()).toEqual(Object.keys(en).sort())
  })
  it('no translation is empty', () => {
    for (const d of [en, itDict]) for (const [k, v] of Object.entries(d)) expect(v, k).not.toBe('')
  })
  it('every literal key used in the code exists', () => {
    const missing: string[] = []
    for (const [file, code] of Object.entries(sources)) {
      for (const m of code.matchAll(/\bt\('([a-zA-Z0-9.]*[a-zA-Z0-9])'(?! \+)/g)) {
        if (!(m[1] in en)) missing.push(`${m[1]} (${file})`)
      }
    }
    expect(Object.keys(sources).length).toBeGreaterThan(5)
    expect(missing).toEqual([])
  })
})
