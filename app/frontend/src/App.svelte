<script lang="ts">
  import { onMount } from 'svelte'
  import { EventsOn } from '../wailsjs/runtime/runtime'
  import Logo from './components/Logo.svelte'
  import Optimize from './components/Optimize.svelte'
  import Settings from './components/Settings.svelte'
  import Automations from './components/Automations.svelte'
  import Stats from './components/Stats.svelte'
  import About from './components/About.svelte'
  import { ui, loadSettings, type Page } from './lib/app.svelte'
  import { t, i18n } from './lib/i18n.svelte'

  const pages: Page[] = ['main', 'automations', 'stats', 'settings']
  const isMac = navigator.userAgent.includes('Mac')

  onMount(() => {
    loadSettings()
    return EventsOn('nav', (p: Page | 'about') => (p === 'about' ? (ui.about = true) : (ui.page = p)))
  })
</script>

<div class="shell" class:mac={isMac}>
  <header style="--wails-draggable:drag">
    <div class="brand">
      <Logo size={22} />
      <span>Diet Lumina</span>
    </div>
    <nav style="--wails-draggable:no-drag" aria-label="Main">
      {#key i18n.lang}
        {#each pages as p}
          <button class="tab" class:active={ui.page === p} onclick={() => (ui.page = p)} aria-current={ui.page === p ? 'page' : undefined}>
            {t('nav.' + p)}
          </button>
        {/each}
      {/key}
    </nav>
    <div class="spacer"></div>
    <button class="ghost info" style="--wails-draggable:no-drag" onclick={() => (ui.about = true)} aria-label={t('nav.about')} title={t('nav.about')}>
      <svg width="16" height="16" viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.5"><circle cx="8" cy="8" r="6.5" /><path d="M8 7.2V11.5M8 4.6v.1" stroke-linecap="round" /></svg>
    </button>
  </header>

  <main>
    {#if ui.settings}
      {#if ui.page === 'main'}<Optimize />
      {:else if ui.page === 'settings'}<Settings />
      {:else if ui.page === 'automations'}<Automations />
      {:else if ui.page === 'stats'}<Stats />
      {/if}
    {/if}
  </main>

  {#if ui.about}
    <About onclose={() => (ui.about = false)} />
  {/if}

  {#if ui.error}
    <div class="toast" role="alert">{ui.error}</div>
  {/if}
</div>

<style>
  .shell { height: 100%; display: flex; flex-direction: column; }
  header {
    height: 52px;
    flex-shrink: 0;
    display: flex;
    align-items: center;
    gap: 16px;
    padding: 0 20px;
    border-bottom: 1px solid var(--line);
    background: var(--surface);
  }
  .mac header { padding-left: 100px; }
  .brand { display: flex; align-items: center; gap: 8px; font-size: 17px; font-weight: 700; letter-spacing: 0.5px; color: var(--accent); }
  nav { display: flex; gap: 8px; }
  .tab { border: none; background: transparent; color: var(--muted); padding: 7px 16px; border-radius: var(--radius-sm); font-size: 13px; font-weight: 500; letter-spacing: 0.3px; }
  .tab:hover { color: var(--text); background: var(--hover); }
  .tab.active { color: var(--accent); background: var(--accent-soft); }
  .info { padding: 6px 8px; }
  main { flex: 1; min-height: 0; display: flex; flex-direction: column; }
  .toast {
    position: fixed;
    right: 20px;
    bottom: 20px;
    min-width: 260px;
    background: var(--surface-2);
    border: 1px solid var(--line-strong);
    border-left: 3px solid var(--danger);
    padding: 12px 16px;
    font-size: 13px;
    border-radius: var(--radius);
    box-shadow: var(--shadow);
    max-width: 60%;
    animation: slideIn 0.2s ease;
  }
  @keyframes slideIn { from { transform: translateX(20px); opacity: 0; } to { transform: translateX(0); opacity: 1; } }
</style>
