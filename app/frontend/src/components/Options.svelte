<script lang="ts">
  import type { engine } from '../../wailsjs/go/models'
  import { t } from '../lib/i18n.svelte'

  let { opts, onchange }: { opts: engine.Options; onchange: () => void } = $props()
  let minSavingPct = $state(5)
  $effect.pre(() => {
    minSavingPct = Math.round((opts.minSaving ?? 0.05) * 100)
  })

  function setMinSaving() {
    opts.minSaving = Math.max(0, Math.min(90, minSavingPct)) / 100
    onchange()
  }
  function setResizeMode() {
    const defaults: Record<number, [number, number]> = { 1: [50, 0], 2: [2048, 0], 3: [1920, 1080], 4: [1200, 0] }
    const d = defaults[opts.resizeMode]
    if (d) [opts.resizeA, opts.resizeB] = d
    onchange()
  }
</script>

<div class="grid">
  <label for="lvl">{t('level.label')}</label>
  <div class="col">
    <select id="lvl" bind:value={opts.level} {onchange}>
      {#each [0, 1, 2] as l}<option value={l}>{t('level.' + l)}</option>{/each}
    </select>
    <span class="faint hint">{t(`level.${opts.level}.hint`)}</span>
  </div>

  <label for="rs">{t('set.resize')}</label>
  <div class="row">
    <select id="rs" bind:value={opts.resizeMode} onchange={setResizeMode}>
      <option value={0}>{t('set.resize.none')}</option>
      <option value={1}>{t('set.resize.percent')}</option>
      <option value={2}>{t('set.resize.long')}</option>
      <option value={3}>{t('set.resize.box')}</option>
      <option value={4}>{t('set.resize.mp')}</option>
    </select>
    {#if opts.resizeMode === 1}
      <input type="number" min="1" max="99" bind:value={opts.resizeA} {onchange} aria-label="%" /> %
    {:else if opts.resizeMode === 2}
      <input type="number" min="16" bind:value={opts.resizeA} {onchange} aria-label="px" /> px
    {:else if opts.resizeMode === 3}
      <input type="number" min="16" bind:value={opts.resizeA} {onchange} aria-label="width" /> ×
      <input type="number" min="16" bind:value={opts.resizeB} {onchange} aria-label="height" />
    {:else if opts.resizeMode === 4}
      <input type="number" min="0.1" step="0.1" value={opts.resizeA / 100}
        onchange={(e) => { opts.resizeA = Math.round(parseFloat((e.target as HTMLInputElement).value) * 100); onchange() }} aria-label="MP" /> MP
    {/if}
  </div>

  <label for="md">{t('set.metadata')}</label>
  <select id="md" bind:value={opts.metadata} {onchange}>
    <option value={0}>{t('set.metadata.keep')}</option>
    <option value={1}>{t('set.metadata.gps')}</option>
    <option value={2}>{t('set.metadata.all')}</option>
  </select>

  <label for="pg">{t('set.progressive')}</label>
  <select id="pg" bind:value={opts.progressive} {onchange}>
    <option value={0}>{t('set.progressive.keep')}</option>
    <option value={1}>{t('set.progressive.never')}</option>
    <option value={2}>{t('set.progressive.always')}</option>
  </select>

  <label for="cl">{t('set.color')}</label>
  <select id="cl" bind:value={opts.color} {onchange}>
    <option value={0}>{t('set.color.auto')}</option>
    <option value={1}>{t('set.color.keep')}</option>
    <option value={2}>{t('set.color.srgb')}</option>
  </select>

  <label for="ms">{t('set.minSaving')}</label>
  <input id="ms" type="number" min="0" max="90" bind:value={minSavingPct} onchange={setMinSaving} />
</div>
<label class="check"><input type="checkbox" bind:checked={opts.skipLowQuality} {onchange} /> {t('set.skipLow')}</label>
<label class="check"><input type="checkbox" bind:checked={opts.force} {onchange} /> {t('set.force')}</label>
<label class="check"><input type="checkbox" bind:checked={opts.allowSecondary} {onchange} /> {t('set.secondary')}</label>

<style>
  .grid { display: grid; grid-template-columns: 220px 1fr; gap: 10px 16px; align-items: center; justify-items: start; }
  .col { display: flex; flex-direction: column; gap: 3px; }
  .hint { font-size: 12px; }
  .check { display: flex; gap: 8px; align-items: center; }
</style>
