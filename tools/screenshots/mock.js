// Stand-in for the Go backend, so the built UI can run in a normal browser with sample
// data. Used only to make the README screenshots (see shoot.mjs); never shipped.
(() => {
  const q = new URLSearchParams(location.search)
  const lang = q.get('lang') || 'en'
  const it = lang === 'it'
  const home = '/Users/anna/Pictures'
  const MB = 1e6

  const options = { level: 1, progressive: 0, metadata: 0, resizeMode: 0, resizeA: 0, resizeB: 0, color: 0,
    skipLowQuality: true, force: false, allowSecondary: false, minSaving: 0.05 }
  const auto = (id, name, folder, photos, heic, videos) => ({ id, name, folder, recursive: true, enabled: true,
    photos, heic, videos, options, output: { mode: 'replace', keepStructure: true, conflict: 0, heicOriginal: 'keep', jpegExt: '.jpg' },
    created: '2026-11-20T10:00:00Z' })
  const settings = {
    version: 1, options,
    output: { mode: 'folder', folder: `${home}/${it ? 'Leggere' : 'Light'}`, suffix: '_dl', keepStructure: true, conflict: 0, heicOriginal: 'keep', jpegExt: '.jpg' },
    recursive: true, workers: 0, notifications: true, sound: false, language: lang, theme: q.get('theme') || 'dark', videoEnabled: true,
    automations: [
      auto('a1', it ? 'Foto dal telefono' : 'Phone photos', `${home}/iPhone`, true, true, false),
      auto('a2', it ? 'Foto esportate' : 'Exported photos', `${home}/Export`, true, false, false),
      auto('a3', it ? 'Video delle vacanze' : 'Holiday videos', '/Users/anna/Movies/2026', false, false, true),
    ],
  }

  // A batch of camera JPEGs: most get 55–65% lighter, a few are skipped.
  const trip = it ? 'Toscana 2026' : 'Tuscany 2026'
  const batch = []
  const seeds = [7.8, 6.9, 8.4, 7.2, 9.1, 6.4, 7.7, 8.8, 5.9, 7.4, 8.1, 6.6, 7.0, 9.4, 6.2, 7.9]
  seeds.forEach((m, i) => {
    const name = `IMG_${4120 + i * 3}.JPG`
    const path = `${home}/${trip}/${name}`
    const skip = i === 5 ? 2 : i === 11 ? 1 : 0
    const ratio = 0.36 + ((i * 37) % 10) / 100
    batch.push({ path, dst: skip ? '' : `${settings.output.folder}/${trip}/${name.replace('.JPG', '.jpg')}`,
      status: skip ? 1 : 0, skip, in: Math.round(m * MB), out: skip ? Math.round(m * MB) : Math.round(m * MB * ratio),
      score: 0, message: '', format: 'jpeg' })
  })
  batch.push({ path: `${home}/${trip}/IMG_4170.HEIC`, dst: `${settings.output.folder}/${trip}/IMG_4170.jpg`, status: 0, skip: 0,
    in: 2.4 * MB, out: 2.1 * MB, score: 0, message: '', format: 'heic' })

  const sum = (a, k) => a.reduce((s, f) => s + f[k], 0)
  const stats = (files, k = 1) => ({ files: files * k, skipped: 3 * k, failed: 0, bytesIn: files * k * 7.6 * MB, bytesOut: files * k * 3.1 * MB })
  const now = Date.now()
  const recent = batch.concat(batch.slice(0, 8)).map((f, i) => ({
    time: new Date(now - i * 7 * 60 * 1000).toISOString(), source: i % 3 === 2 ? 'agent' : 'app', path: f.path, dst: f.dst,
    status: f.status, skip: f.skip, bytesIn: f.in, bytesOut: f.out,
  }))
  const agentStatus = {
    installed: true, running: true,
    status: { version: '0.9.0', paused: false, videoReady: true, totals: stats(412),
      automations: [
        { id: 'a1', name: settings.automations[0].name, active: true, busy: false, saved: 1.84e9, files: 318 },
        { id: 'a2', name: settings.automations[1].name, active: true, busy: true, saved: 2.9e8, files: 61 },
        { id: 'a3', name: settings.automations[2].name, active: true, busy: false, saved: 3.1e9, files: 33 },
      ] },
  }

  // Wails runtime: events.
  const listeners = {}
  const emit = (name, ...args) => (listeners[name] || []).forEach((cb) => cb(...args))
  window.runtime = {
    EventsOnMultiple(name, cb) {
      ;(listeners[name] ||= []).push(cb)
      return () => (listeners[name] = listeners[name].filter((x) => x !== cb))
    },
    EventsOff() {}, EventsOffAll() {}, EventsEmit: emit,
    LogPrint() {}, LogTrace() {}, LogDebug() {}, LogInfo() {}, LogWarning() {}, LogError() {}, LogFatal() {},
    OnFileDrop() {}, OnFileDropOff() {}, BrowserOpenURL() {}, WindowSetTitle() {},
  }

  const ok = (v) => Promise.resolve(v)
  window.go = { main: { Service: {
    GetSettings: () => ok(structuredClone(settings)),
    DefaultSettings: () => ok(structuredClone(settings)),
    SaveSettings: () => ok(),
    Info: () => ok({ version: '0.9.0', engine: '0.9.0', os: 'darwin/arm64', videoReady: true, videoError: '',
      encoder: 'hevc_videotoolbox', configDir: '/Users/anna/Library/Application Support/DietLumina' }),
    AgentStatus: () => ok(structuredClone(agentStatus)),
    SetAgent: () => ok(structuredClone(agentStatus)),
    PauseAgent: () => ok(structuredClone(agentStatus)),
    NewAutomation: () => ok(auto('new', '', '', true, true, false)),
    ValidateAutomation: () => ok(''),
    Stats: () => ok({ app: stats(1287), agent: stats(412), today: stats(52) }),
    Recent: () => ok(recent),
    ExportLog: () => ok(''), Reveal: () => ok(), OpenURL: () => ok(), PickFiles: () => ok([]), PickFolder: () => ok(''),
    Cancel: () => ok(), UIReady: () => ok([]),
    Start: () => {
      // Replay the sample batch as events, as the Go side does.
      setTimeout(() => {
        emit('batch:start', batch.length)
        emit('batch:files', batch)
        const done = batch.filter((f) => f.status === 0)
        emit('batch:done', { total: batch.length, ok: done.length, skipped: batch.length - done.length, failed: 0,
          bytesIn: sum(done, 'in'), bytesOut: sum(done, 'out'), elapsed: 14e9, canceled: false })
      }, 50)
      return ok(batch.length)
    },
  } } }
  // Lets the screenshot script start the sample batch, like a drop on the window.
  window.__demoDrop = () => emit('drop', [`${home}/${trip}`])
})()
