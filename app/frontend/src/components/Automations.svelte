<script lang="ts">
  import { onMount } from 'svelte'
  import * as Svc from '../../wailsjs/go/main/Service'
  import type { config, main } from '../../wailsjs/go/models'
  import { ui, saveSettings, showError } from '../lib/app.svelte'
  import { t, i18n } from '../lib/i18n.svelte'
  import { bytes, shortPath } from '../lib/format'
  import Options from './Options.svelte'
  import OutputOptions from './OutputOptions.svelte'

  const s = $derived(ui.settings!)
  let agent: main.AgentView | null = $state(null)
  let editing: config.Automation | null = $state(null)
  let isNew = $state(false)
  let formError = $state('')
  let busy = $state(false)

  async function refresh() {
    agent = await Svc.AgentStatus()
  }

  onMount(() => {
    refresh()
    const id = setInterval(refresh, 2500)
    return () => clearInterval(id)
  })

  async function toggleAgent() {
    busy = true
    try {
      agent = await Svc.SetAgent(!(agent?.installed || agent?.running))
      if (agent.error) showError(agent.error)
    } finally {
      busy = false
    }
  }

  async function add() {
    editing = await Svc.NewAutomation()
    editing.name = t('auto.title') + ' ' + (s.automations.length + 1)
    isNew = true
    formError = ''
  }

  function edit(a: config.Automation) {
    editing = JSON.parse(JSON.stringify(a))
    isNew = false
    formError = ''
  }

  async function pickWatched() {
    const d = await Svc.PickFolder(t('auto.folder'))
    if (d && editing) {
      editing.folder = d
      if (isNew) editing.name = d.split(/[\\/]/).pop() || editing.name
    }
  }

  async function save() {
    if (!editing) return
    formError = await Svc.ValidateAutomation(editing)
    if (formError) return
    const list = [...(s.automations ?? [])]
    const i = list.findIndex((a) => a.id === editing!.id)
    if (i >= 0) list[i] = editing
    else list.push(editing)
    s.automations = list
    try {
      await saveSettings()
      editing = null
      if (!agent?.running) {
        agent = await Svc.SetAgent(true)
        if (agent.error) showError(agent.error)
      }
    } catch (e) {
      showError(e)
    }
  }

  async function remove(a: config.Automation) {
    s.automations = s.automations.filter((x) => x.id !== a.id)
    await saveSettings()
    editing = null
  }

  async function toggle(a: config.Automation) {
    a.enabled = !a.enabled
    await saveSettings()
  }

  function live(id: string) {
    return agent?.status?.automations?.find((x) => x.id === id)
  }
</script>

<section class="page scroll">
  <div class="row"><h2>{t('auto.title')}</h2></div>
  <p class="muted intro">{t('auto.intro')}</p>

  <div class="card row agent">
    <span class="led" class:on={agent?.running}></span>
    <div>
      <div class="strong">{t('auto.agent')}</div>
      <div class="muted small">
        {agent?.running ? t('auto.agent.on') : t('auto.agent.off')}
        {#if agent?.status?.paused} · {t('auto.pause')}{/if}
      </div>
    </div>
    <div class="spacer"></div>
    {#if agent?.running}
      <button class="ghost" onclick={async () => (agent = await Svc.PauseAgent(!agent?.status?.paused))}>
        {agent?.status?.paused ? t('auto.resume') : t('auto.pause')}
      </button>
    {/if}
    <button class="switch" class:on={agent?.running} disabled={busy} onclick={toggleAgent} role="switch" aria-checked={!!agent?.running} aria-label={t('auto.agent')}>
      <span></span>
    </button>
  </div>

  {#if editing}
    <div class="card editor">
      <div class="grid">
        <label for="an">{t('auto.name')}</label>
        <input id="an" type="text" bind:value={editing.name} />
        <label for="af">{t('auto.folder')}</label>
        <div class="row">
          <button id="af" onclick={pickWatched}>{t('dest.choose')}</button>
          <span class="mono" class:faint={!editing.folder}>{editing.folder ? shortPath(editing.folder, 44) : t('dest.none')}</span>
        </div>
        <span>{t('auto.types')}</span>
        <div class="row wrap">
          <label class="check"><input type="checkbox" bind:checked={editing.photos} /> {t('auto.photos')}</label>
          <label class="check"><input type="checkbox" bind:checked={editing.heic} /> {t('auto.heic')}</label>
          {#if s.videoEnabled}<label class="check"><input type="checkbox" bind:checked={editing.videos} /> {t('auto.videos')}</label>{/if}
        </div>
        <span></span>
        <label class="check"><input type="checkbox" bind:checked={editing.recursive} /> {t('set.recursive')}</label>
      </div>
      <hr />
      <OutputOptions out={editing.output} onchange={() => {}} requireFolder />
      <hr />
      <Options opts={editing.options} onchange={() => {}} />
      {#if formError}<div class="err">{formError}</div>{/if}
      <div class="row">
        {#if !isNew}<button class="danger" onclick={() => remove(editing!)}>{t('auto.delete')}</button>{/if}
        <div class="spacer"></div>
        <button class="ghost" onclick={() => (editing = null)}>{t('auto.cancel')}</button>
        <button class="primary" onclick={save}>{t('auto.save')}</button>
      </div>
    </div>
  {:else}
    {#each s.automations ?? [] as a (a.id)}
      {@const st = live(a.id)}
      <div class="card row rule" class:off={!a.enabled}>
        <span class="led" class:on={a.enabled && st?.active} class:busy={st?.busy} class:bad={!!st?.lastError}></span>
        <div class="grow">
          <div class="strong">{a.name}</div>
          <div class="mono faint">{shortPath(a.folder, 60)}</div>
          <div class="small muted">
            {#if !agent?.running}{t('auto.notRunning')}
            {:else if st}
              {st.busy ? t('auto.busy') : t('auto.idle')} · {t('auto.files', { n: st.files, saved: bytes(st.saved, i18n.lang) })}
              {#if st.lastError}<span class="err"> · {st.lastError}</span>{/if}
            {/if}
          </div>
        </div>
        <label class="check small"><input type="checkbox" checked={a.enabled} onchange={() => toggle(a)} /> {t('auto.enabled')}</label>
        <button class="ghost" onclick={() => edit(a)}>{t('auto.edit')}</button>
      </div>
    {:else}
      <div class="empty muted">{t('auto.empty')}</div>
    {/each}
    <div><button class="primary" onclick={add}>+ {t('auto.add')}</button></div>
  {/if}
</section>

<style>
  .page { flex: 1; padding: 20px 24px 28px; display: flex; flex-direction: column; gap: 12px; }
  .intro { margin: 0 0 4px; max-width: 620px; }
  .strong { font-weight: 600; }
  .small { font-size: 12px; }
  .grow { flex: 1; min-width: 0; }
  .wrap { flex-wrap: wrap; }
  .led { width: 9px; height: 9px; border-radius: 50%; background: var(--faint); flex: none; }
  .led.on { background: var(--success); box-shadow: 0 0 8px var(--success); }
  .led.busy { background: var(--accent); box-shadow: 0 0 8px var(--accent); animation: blink 1s infinite; }
  .led.bad { background: var(--danger); box-shadow: none; }
  @keyframes blink { 50% { opacity: .4; } }
  .rule.off { opacity: 0.6; }
  .empty { padding: 30px; text-align: center; border: 1px dashed var(--line-strong); border-radius: var(--radius); }
  .editor { display: flex; flex-direction: column; gap: 12px; }
  .grid { display: grid; grid-template-columns: 220px 1fr; gap: 10px 16px; align-items: center; justify-items: start; }
  .check { display: flex; gap: 8px; align-items: center; }
  hr { border: none; border-top: 1px solid var(--line); width: 100%; margin: 4px 0; }
  .err { color: var(--danger); }
  .switch { width: 42px; height: 24px; border-radius: 12px; padding: 0; position: relative; background: var(--surface-2); border: 1px solid var(--line-strong); }
  .switch span { position: absolute; top: 2px; left: 2px; width: 18px; height: 18px; border-radius: 50%; background: var(--muted); transition: left .15s, background .15s; }
  .switch.on { background: var(--accent-soft); border-color: var(--accent); }
  .switch.on span { left: 20px; background: var(--accent); }
</style>
