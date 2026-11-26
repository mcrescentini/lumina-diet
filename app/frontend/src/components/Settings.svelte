<script lang="ts">
  import * as Svc from '../../wailsjs/go/main/Service'
  import { ui, saveSettings, showError } from '../lib/app.svelte'
  import { t } from '../lib/i18n.svelte'
  import Options from './Options.svelte'
  import OutputOptions from './OutputOptions.svelte'

  const s = $derived(ui.settings!)
  let savedFlash = $state(false)
  let timer: ReturnType<typeof setTimeout>

  async function save() {
    try {
      await saveSettings()
      savedFlash = true
      clearTimeout(timer)
      timer = setTimeout(() => (savedFlash = false), 1200)
    } catch (e) {
      showError(e)
    }
  }

  async function reset() {
    const d = await Svc.DefaultSettings()
    d.automations = s.automations
    ui.settings = d
    save()
  }
</script>

<section class="page scroll">
  <div class="head row">
    <h2>{t('set.title')}</h2>
    <div class="spacer"></div>
    {#if savedFlash}<span class="saved">✓ {t('set.saved')}</span>{/if}
    <button class="ghost" onclick={reset}>{t('set.reset')}</button>
  </div>

  <div class="card">
    <h3>{t('set.quality')}</h3>
    <Options opts={s.options} onchange={save} />
  </div>

  <div class="card">
    <h3>{t('set.output')}</h3>
    <OutputOptions out={s.output} onchange={save} />
    <label class="check"><input type="checkbox" bind:checked={s.recursive} onchange={save} /> {t('set.recursive')}</label>
  </div>

  <div class="card">
    <h3>{t('set.app')}</h3>
    <div class="grid">
      <label for="lang">{t('set.language')}</label>
      <select id="lang" bind:value={s.language} onchange={save}>
        <option value="">{t('set.language.auto')}</option>
        <option value="it">Italiano</option>
        <option value="en">English</option>
      </select>
      <label for="theme">{t('set.theme')}</label>
      <select id="theme" bind:value={s.theme} onchange={save}>
        <option value="system">{t('set.theme.system')}</option>
        <option value="dark">{t('set.theme.dark')}</option>
        <option value="light">{t('set.theme.light')}</option>
      </select>
      <label for="workers">{t('set.workers')}</label>
      <input id="workers" type="number" min="0" max="32" bind:value={s.workers} onchange={save} />
    </div>
    <label class="check"><input type="checkbox" bind:checked={s.notifications} onchange={save} /> {t('set.notifications')}</label>
    <label class="check"><input type="checkbox" bind:checked={s.sound} onchange={save} /> {t('set.sound')}</label>
    <label class="check"><input type="checkbox" bind:checked={s.videoEnabled} onchange={save} /> {t('set.video')}</label>
  </div>
</section>

<style>
  .page { flex: 1; padding: 20px 24px 28px; display: flex; flex-direction: column; gap: 14px; }
  .head { margin-bottom: 4px; }
  .saved { color: var(--success); font-size: 13px; }
  .card { display: flex; flex-direction: column; gap: 10px; }
  .card h3 { margin-bottom: 4px; }
  .grid { display: grid; grid-template-columns: 220px auto; gap: 10px 16px; align-items: center; justify-items: start; }
  .check { display: flex; gap: 8px; align-items: center; }
</style>
