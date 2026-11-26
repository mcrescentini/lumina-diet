<script lang="ts">
  import { onMount } from 'svelte'
  import * as Svc from '../../wailsjs/go/main/Service'
  import type { main, store } from '../../wailsjs/go/models'
  import { t, i18n } from '../lib/i18n.svelte'
  import { bytes, percent, basename } from '../lib/format'
  import { showError } from '../lib/app.svelte'

  let stats = $state<main.StatsView | null>(null)
  let recent = $state<store.LogEntry[]>([])

  onMount(async () => {
    stats = await Svc.Stats()
    recent = await Svc.Recent(200)
  })

  const total = $derived(stats ? stats.app.bytesIn - stats.app.bytesOut + stats.agent.bytesIn - stats.agent.bytesOut : 0)
  const totalIn = $derived(stats ? stats.app.bytesIn + stats.agent.bytesIn : 0)

  async function exportLog() {
    try {
      const p = await Svc.ExportLog()
      if (p) Svc.Reveal(p)
    } catch (e) {
      showError(e)
    }
  }
</script>

<section class="page scroll">
  <div class="row">
    <h2>{t('stats.title')}</h2>
    <div class="spacer"></div>
    <button class="ghost" onclick={exportLog}>{t('stats.export')}</button>
  </div>
  {#if stats}
    <div class="hero card">
      <div class="muted">{t('stats.total')}</div>
      <div class="num">{bytes(total, i18n.lang)}</div>
      <div class="muted">{percent(total, totalIn, i18n.lang)} · {t('stats.files', { n: stats.app.files + stats.agent.files })}</div>
    </div>
    <div class="tiles">
      {#each [['stats.today', stats.today], ['stats.app', stats.app], ['stats.agent', stats.agent]] as [k, v]}
        {@const st = v as store.Stats}
        <div class="card tile">
          <div class="muted small">{t(k as string)}</div>
          <div class="val">{bytes(st.bytesIn - st.bytesOut, i18n.lang)}</div>
          <div class="faint small">{t('stats.files', { n: st.files })}</div>
        </div>
      {/each}
    </div>
  {/if}

  <h3>{t('stats.recent')}</h3>
  <div class="list">
    {#each recent as e}
      <div class="item">
        <span class="dot" class:ok={e.status === 0} class:fail={e.status < 0}></span>
        <span class="name" title={e.path}>{basename(e.path)}</span>
        {#if e.status === 0}
          <span class="mono muted">{bytes(e.bytesIn, i18n.lang)} → {bytes(e.bytesOut, i18n.lang)}</span>
        {:else}
          <span class="faint small reason">{e.skip ? t('skip.' + e.skip) : e.message}</span>
        {/if}
        <span class="faint small">{new Date(e.time).toLocaleString(i18n.lang, { dateStyle: 'short', timeStyle: 'short' })}</span>
      </div>
    {:else}
      <div class="muted empty">{t('stats.none')}</div>
    {/each}
  </div>
</section>

<style>
  .page { flex: 1; padding: 20px 24px 28px; display: flex; flex-direction: column; gap: 14px; }
  .hero { text-align: center; padding: 26px; background: radial-gradient(ellipse at 50% 120%, var(--accent-soft), transparent 70%), var(--surface); }
  .num { font-size: 44px; font-weight: 750; color: var(--accent); letter-spacing: -0.03em; font-variant-numeric: tabular-nums; }
  .tiles { display: grid; grid-template-columns: repeat(3, 1fr); gap: 12px; }
  .val { font-size: 20px; font-weight: 650; margin: 2px 0; }
  .small { font-size: 12px; }
  h3 { margin-top: 8px; }
  .list { border: 1px solid var(--line); border-radius: var(--radius); background: var(--bg-2); }
  .item { display: flex; align-items: center; gap: 10px; padding: 7px 14px; font-size: 13px; }
  .item + .item { border-top: 1px solid var(--line); }
  .name { flex: 1; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .reason { max-width: 40%; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .dot { width: 7px; height: 7px; border-radius: 50%; background: var(--faint); flex: none; }
  .dot.ok { background: var(--success); }
  .dot.fail { background: var(--danger); }
  .empty { padding: 24px; text-align: center; }
</style>
