<script lang="ts">
  import { onMount } from 'svelte'
  import * as Svc from '../../wailsjs/go/main/Service'
  import { EventsOn } from '../../wailsjs/runtime/runtime'
  import type { main } from '../../wailsjs/go/models'
  import type { FileView, Summary } from '../lib/types'
  import Logo from './Logo.svelte'
  import { ui, saveSettings, showError, type Mode } from '../lib/app.svelte'
  import { t, i18n } from '../lib/i18n.svelte'
  import { bytes, percent, basename, shortPath } from '../lib/format'
  import { chime } from '../lib/sound'

  type Phase = 'idle' | 'running' | 'done'
  let phase: Phase = $state('idle')
  let total = $state(0)
  let files: FileView[] = $state([])
  let progress: Record<string, number> = $state({})
  let summary: Summary | null = $state(null)
  let hover = $state(false)
  let showDetails = $state(false)

  const s = $derived(ui.settings!)
  const done = $derived(files.length)
  const ok = $derived(files.filter((f) => f.status === 0))
  const savedIn = $derived(ok.reduce((a, f) => a + f.in, 0))
  const savedOut = $derived(ok.reduce((a, f) => a + f.out, 0))
  const saved = $derived(savedIn - savedOut)
  const fraction = $derived(
    total ? (done + Object.values(progress).reduce((a, b) => a + b, 0)) / total : 0,
  )
  const heicGrew = $derived(ok.some((f) => f.format === 'heic' && f.out > f.in))
  const modes: Mode[] = $derived(s.videoEnabled ? ['photos', 'heic', 'videos'] : ['photos', 'heic'])

  async function start(paths: string[]) {
    if (!paths?.length || phase === 'running') return
    let output = undefined
    if (s.output.mode === 'folder' && !s.output.folder) {
      const dir = await Svc.PickFolder(t('dest.choose'))
      if (!dir) return
      s.output.folder = dir
      await saveSettings()
    }
    files = []
    progress = {}
    summary = null
    showDetails = false
    try {
      phase = 'running'
      const n = await Svc.Start({ paths, mode: ui.mode, output } as main.BatchRequest)
      if (n === 0) {
        phase = 'done'
        total = 0
      } else total = n
    } catch (e) {
      phase = 'idle'
      showError(e)
    }
  }

  async function choose() {
    try {
      const p = await Svc.PickFiles()
      if (p?.length) start(p)
    } catch (e) {
      showError(e)
    }
  }

  async function chooseFolder() {
    const dir = await Svc.PickFolder(t('dest.choose'))
    if (dir) {
      s.output.folder = dir
      await saveSettings()
    }
  }

  function setMode(m: Mode) {
    ui.mode = m
  }

  function reason(f: FileView): string {
    if (f.status === 1) return f.skip ? t('skip.' + f.skip) : f.message
    return f.message || t('status.fail')
  }

  onMount(() => {
    const offs = [
      EventsOn('drop', (paths: string[]) => {
        hover = false
        start(paths)
      }),
      EventsOn('open', choose),
      EventsOn('batch:start', (n: number) => (total = n)),
      EventsOn('batch:files', (fs: FileView[]) => {
        files = [...files, ...fs]
        const p = { ...progress }
        for (const f of fs) delete p[f.path]
        progress = p
      }),
      EventsOn('batch:progress', (p: Record<string, number>) => (progress = p)),
      EventsOn('batch:done', (sum: Summary) => {
        summary = sum
        phase = 'done'
        if (s.sound && sum.ok > 0) chime()
      }),
    ]
    Svc.UIReady().then((p) => {
      if (p?.length) start(p)
    })
    const dragOver = (e: DragEvent) => {
      e.preventDefault()
      if (phase !== 'running') hover = true
    }
    const dragLeave = (e: DragEvent) => {
      if (!e.relatedTarget) hover = false
    }
    window.addEventListener('dragover', dragOver)
    window.addEventListener('dragleave', dragLeave)
    window.addEventListener('drop', () => (hover = false))
    return () => {
      offs.forEach((o) => o())
      window.removeEventListener('dragover', dragOver)
      window.removeEventListener('dragleave', dragLeave)
    }
  })
</script>

<section class="view">
  {#if phase === 'idle'}
    <div class="modes" role="tablist">
      {#each modes as m}
        <button role="tab" aria-selected={ui.mode === m} class:sel={ui.mode === m} onclick={() => setMode(m)}>{t('mode.' + m)}</button>
      {/each}
    </div>

    <button class="drop" class:hover onclick={choose} aria-label={t('drop.choose')}>
      <div class="halo"></div>
      <Logo size={hover ? 66 : 56} animate={hover} />
      <div class="title">{hover ? t('drop.release') : t('drop.title.' + ui.mode)}</div>
      <div class="sub muted">{t('drop.subtitle.' + ui.mode)}</div>
      <div class="or faint">{t('drop.or')} <span class="link">{t('drop.choose')}</span></div>
    </button>

    <div class="bar card">
      <div class="field">
        <span class="lbl">{t('level.label')}</span>
        <div class="seg">
          {#each [0, 1, 2] as l}
            <button class:sel={s.options.level === l} title={t(`level.${l}.hint`)} onclick={() => { s.options.level = l; saveSettings() }}>{t('level.' + l)}</button>
          {/each}
        </div>
      </div>
      <div class="field grow">
        <span class="lbl">{t('dest.label')}</span>
        <div class="row">
          <select bind:value={s.output.mode} onchange={saveSettings}>
            <option value="replace">{t('dest.replace')}</option>
            <option value="folder">{t('dest.folder')}</option>
            <option value="suffix">{t('dest.suffix')}</option>
          </select>
          {#if s.output.mode === 'folder'}
            <button class="ghost path" onclick={chooseFolder} title={s.output.folder}>
              {s.output.folder ? shortPath(s.output.folder, 34) : t('dest.choose')}
            </button>
          {:else if s.output.mode === 'suffix'}
            <input type="text" bind:value={s.output.suffix} onchange={saveSettings} style="width:80px" aria-label="suffix" />
          {/if}
        </div>
      </div>
    </div>
  {:else}
    <div class="progress-view">
      <div class="headline">
        {#if phase === 'running'}
          <Logo size={34} animate />
          <div>
            <h2>{t('proc.title')}</h2>
            <div class="muted">{t('proc.files', { done, total })}</div>
          </div>
        {:else}
          <Logo size={34} />
          <div>
            <h2>{summary?.canceled ? t('res.cancelled') : t('res.title')}</h2>
            <div class="muted">
              {#if total === 0}{t('res.nothing')}{:else}
                {ok.length} {t('res.optimized')} · {files.filter((f) => f.status === 1).length} {t('res.skipped')}
                {#if files.some((f) => f.status < 0 && f.status !== -6)} · <span class="err">{files.filter((f) => f.status < 0 && f.status !== -6).length} {t('res.failed')}</span>{/if}
              {/if}
            </div>
          </div>
        {/if}
        <div class="spacer"></div>
        <div class="big">
          {#key i18n.lang}
            <div class="num">{bytes(saved, i18n.lang)}</div>
            <div class="muted small">{phase === 'running' ? t('proc.saved') : `${t('res.saved')} · ${percent(saved, savedIn, i18n.lang)}`}</div>
          {/key}
        </div>
      </div>

      <div class="meter" role="progressbar" aria-valuemin="0" aria-valuemax="100" aria-valuenow={Math.round(fraction * 100)}>
        <div class="fill" style="width:{Math.min(100, fraction * 100)}%"></div>
      </div>

      {#if phase === 'done' && heicGrew}
        <p class="note muted">{t('res.heicNote')}</p>
      {/if}

      <div class="list scroll">
        {#each [...files].reverse().slice(0, showDetails || phase === 'running' ? 500 : 8) as f (f.path)}
          <div class="item">
            <span class="dot" class:ok={f.status === 0} class:skip={f.status === 1} class:fail={f.status < 0}></span>
            <span class="name" title={f.path}>{basename(f.path)}</span>
            {#if f.status === 0}
              <span class="muted mono">{bytes(f.in, i18n.lang)} → {bytes(f.out, i18n.lang)}</span>
              <span class="gain" class:grew={f.out > f.in}>{f.out > f.in ? '+' : '−'}{percent(Math.abs(f.in - f.out), f.in, i18n.lang)}</span>
            {:else}
              <span class="faint reason">{reason(f)}</span>
            {/if}
            {#if f.dst}
              <button class="ghost tiny" onclick={() => Svc.Reveal(f.dst)} title={f.dst}>{t('res.reveal')}</button>
            {/if}
          </div>
        {/each}
        {#each Object.keys(progress) as p}
          <div class="item">
            <span class="dot run"></span><span class="name">{basename(p)}</span>
            <span class="muted mono">{Math.round(progress[p] * 100)}%</span>
          </div>
        {/each}
      </div>

      <div class="actions">
        {#if phase === 'running'}
          <button onclick={() => Svc.Cancel()}>{t('proc.cancel')}</button>
        {:else}
          {#if files.length > 8}<button class="ghost" onclick={() => (showDetails = !showDetails)}>{t('res.details')}</button>{/if}
          <div class="spacer"></div>
          <button class="primary" onclick={() => (phase = 'idle')}>{t('res.again')}</button>
        {/if}
      </div>
    </div>
  {/if}
</section>

<style>
  .view { flex: 1; display: flex; flex-direction: column; gap: 16px; padding: 18px 22px 22px; min-height: 0; }
  .modes { display: flex; gap: 4px; align-self: center; background: var(--bg-2); padding: 3px; border-radius: 10px; border: 1px solid var(--line); }
  .modes button { border: none; background: transparent; color: var(--muted); padding: 6px 16px; border-radius: 7px; }
  .modes button.sel { background: var(--surface-2); color: var(--text); box-shadow: 0 1px 2px rgba(0,0,0,.25); }

  .drop {
    position: relative;
    flex: 1;
    min-height: 220px;
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 10px;
    border: 1.5px dashed var(--line-strong);
    border-radius: 18px;
    background: radial-gradient(ellipse at 50% 60%, var(--accent-soft), transparent 60%), var(--bg-2);
    overflow: hidden;
    transition: border-color 0.2s, background 0.2s;
  }
  .drop:hover { background: radial-gradient(ellipse at 50% 60%, var(--accent-soft), transparent 70%), var(--bg-2); }
  .drop.hover { border-color: var(--accent); border-style: solid; }
  .halo { position: absolute; width: 360px; height: 360px; border-radius: 50%; background: radial-gradient(circle, var(--accent-soft), transparent 65%); opacity: 0; transition: opacity .3s; pointer-events: none; }
  .drop.hover .halo { opacity: 1; animation: pulse 1.6s ease-in-out infinite; }
  @keyframes pulse { 50% { transform: scale(1.12); } }
  .title { font-size: 19px; font-weight: 600; margin-top: 8px; }
  .sub { max-width: 420px; text-align: center; }
  .or { font-size: 13px; margin-top: 4px; }
  .link { color: var(--accent); }

  .bar { display: flex; gap: 26px; padding: 14px 18px; align-items: flex-end; flex-wrap: wrap; }
  .field { display: flex; flex-direction: column; gap: 6px; }
  .field.grow { flex: 1; }
  .lbl { font-size: 12px; color: var(--muted); }
  .seg { display: flex; border: 1px solid var(--line-strong); border-radius: var(--radius-sm); overflow: hidden; }
  .seg button { border: none; border-radius: 0; background: transparent; padding: 6px 14px; color: var(--muted); }
  .seg button + button { border-left: 1px solid var(--line-strong); }
  .seg button.sel { background: var(--accent-soft); color: var(--accent); font-weight: 600; }
  .path { max-width: 280px; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; color: var(--accent); }

  .progress-view { flex: 1; display: flex; flex-direction: column; gap: 14px; min-height: 0; }
  .headline { display: flex; align-items: center; gap: 14px; }
  .big { text-align: right; }
  .num { font-size: 30px; font-weight: 700; letter-spacing: -0.02em; color: var(--accent); font-variant-numeric: tabular-nums; }
  .small { font-size: 12px; }
  .err { color: var(--danger); }
  .meter { height: 6px; background: var(--surface-2); border-radius: 6px; overflow: hidden; }
  .fill { height: 100%; background: linear-gradient(90deg, var(--accent-2), var(--accent)); transition: width 0.25s ease-out; }
  .note { margin: 0; font-size: 13px; }
  .list { flex: 1; min-height: 0; border: 1px solid var(--line); border-radius: var(--radius); background: var(--bg-2); padding: 4px 0; }
  .item { display: flex; align-items: center; gap: 10px; padding: 6px 14px; font-size: 13px; }
  .item + .item { border-top: 1px solid var(--line); }
  .name { flex: 1; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .reason { max-width: 50%; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .gain { color: var(--success); font-weight: 600; width: 48px; text-align: right; font-variant-numeric: tabular-nums; }
  .gain.grew { color: var(--warning); }
  .dot { width: 7px; height: 7px; border-radius: 50%; background: var(--faint); flex: none; }
  .dot.ok { background: var(--success); }
  .dot.skip { background: var(--faint); }
  .dot.fail { background: var(--danger); }
  .dot.run { background: var(--accent); animation: blink 1s infinite; }
  @keyframes blink { 50% { opacity: 0.3; } }
  .tiny { padding: 2px 8px; font-size: 12px; }
  .actions { display: flex; gap: 10px; }
</style>
