import { describe, expect, it } from 'vitest'
import { basename, bytes, dirname, percent, shortPath } from './format'

describe('format', () => {
  it('bytes', () => {
    expect(bytes(0)).toBe('0 B')
    expect(bytes(999)).toBe('999 B')
    expect(bytes(1500)).toBe('1.50 KB')
    expect(bytes(45_500_000)).toBe('45.5 MB')
    expect(bytes(-2_000_000)).toBe('−2.00 MB')
    expect(bytes(1500, 'it')).toBe('1,50 KB')
  })
  it('percent', () => {
    expect(percent(61, 100)).toBe('61%')
    expect(percent(1, 0)).toBe('0%')
  })
  it('paths', () => {
    expect(basename('/a/b/c.jpg')).toBe('c.jpg')
    expect(basename('C:\\x\\y.heic')).toBe('y.heic')
    expect(dirname('/a/b/c.jpg')).toBe('/a/b')
    expect(shortPath('/a/very/long/path/that/goes/on/and/on/photo.jpg', 20).length).toBe(19)
  })
})
