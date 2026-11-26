// A short original two-note chime synthesized with WebAudio (no audio assets).
export function chime() {
  try {
    const ctx = new AudioContext()
    const now = ctx.currentTime
    for (const [i, f] of [659.25, 987.77].entries()) {
      const o = ctx.createOscillator()
      const g = ctx.createGain()
      o.type = 'sine'
      o.frequency.value = f
      const t0 = now + i * 0.11
      g.gain.setValueAtTime(0, t0)
      g.gain.linearRampToValueAtTime(0.12, t0 + 0.015)
      g.gain.exponentialRampToValueAtTime(0.0001, t0 + 0.6)
      o.connect(g).connect(ctx.destination)
      o.start(t0)
      o.stop(t0 + 0.65)
    }
    setTimeout(() => ctx.close(), 1000)
  } catch {
    /* audio unavailable */
  }
}
