<script lang="ts">
  // The About window: Diet Lumina, who made it (Rootlabs), licence, credits.
  import { onMount } from 'svelte'
  import * as Svc from '../../wailsjs/go/main/Service'
  import type { main } from '../../wailsjs/go/models'
  import { t } from '../lib/i18n.svelte'
  import { DONATE_URL, NOTICES } from '../lib/notices'
  import icon from '../assets/icon.png'
  import rootlabs from '../assets/rootlabs.png'

  let { onclose }: { onclose: () => void } = $props()

  const SITE = 'https://rootlabs.it/'
  let info: main.InfoView | null = $state(null)
  let closeBtn: HTMLButtonElement | undefined = $state()

  onMount(() => {
    Svc.Info().then((i) => (info = i))
    closeBtn?.focus()
  })

  function onkeydown(e: KeyboardEvent) {
    if (e.key === 'Escape') onclose()
  }
</script>

<svelte:window {onkeydown} />

<!-- svelte-ignore a11y_click_events_have_key_events, a11y_no_static_element_interactions -->
<div class="backdrop" onclick={(e) => e.target === e.currentTarget && onclose()}>
  <div class="dialog scroll" role="dialog" aria-modal="true" aria-labelledby="about-title">
    <div class="hero">
      <img src={icon} alt="" width="80" height="80" />
      <h2 id="about-title">Diet Lumina</h2>
      {#if info}
        <span class="badge">{t('about.version', { v: info.version })}</span>
        <span class="dim">{t('about.build', { e: info.engine, os: info.os })}</span>
      {/if}
      <p class="desc">{t('about.description')}</p>
      <span class="dim">{t('about.platforms')}</span>
    </div>

    <button class="maker" onclick={() => Svc.OpenURL(SITE)} title={SITE}>
      <img src={rootlabs} alt="Rootlabs" width="56" height="56" />
      <span class="maker-text">
        <span class="made-by">{t('about.madeBy')}</span>
        <span class="wordmark"><span class="root">root</span><span class="labs">labs</span></span>
        <span class="claim">{t('about.rootlabs')}</span>
        <span class="site">rootlabs.it ↗</span>
      </span>
    </button>

    <div class="licence">
      <strong>{t('about.copyright')}</strong>
      <span class="dim">{t('about.gpl')}</span>
    </div>

    {#if DONATE_URL}
      <div class="donate">
        <span class="dim">{t('about.free')}</span>
        <button class="primary" onclick={() => Svc.OpenURL(DONATE_URL)}>♥ {t('about.donate')}</button>
      </div>
    {/if}

    <details>
      <summary>{t('about.credits')}</summary>
      <ul>
        <li>{t('about.credits.jpegli')}</li>
        <li>{t('about.credits.heic')}</li>
        <li>{t('about.credits.video')}</li>
        <li>{t('about.credits.ui')}</li>
        <li>{t('about.credits.full')}</li>
        <li>{t('about.trademark')}</li>
      </ul>
    </details>

    <details>
      <summary>{t('about.system')}</summary>
      <ul>
        <li>{t('about.privacy')}</li>
        {#if info}
          <li>{#if info.videoReady}{t('about.video.ok', { e: info.encoder })}{:else}{t('about.video.no', { e: info.videoError })}{/if}</li>
          <li>{t('about.config')}: <span class="mono">{info.configDir}</span></li>
        {/if}
      </ul>
    </details>

    <details>
      <summary>{t('about.licenses')}</summary>
      <div class="lic">
        {#each NOTICES as n}
          <div class="lic-item">
            <div class="strong">{n.name} <span class="dim">— {n.license}</span></div>
            <div class="dim">{n.copyright}</div>
            {#if n.url}<div class="dim mono">{n.url}</div>{/if}
          </div>
        {/each}
      </div>
    </details>

    <div class="actions">
      <button bind:this={closeBtn} onclick={onclose}>{t('about.close')}</button>
    </div>
  </div>
</div>

<style>
  /* Rootlabs brand colours (from the logo). */
  .backdrop {
    --lime: #d6f45b;
    --ink: #0c0d0b;
    position: fixed;
    inset: 0;
    z-index: 50;
    display: flex;
    align-items: center;
    justify-content: center;
    background: rgba(0, 0, 0, 0.5);
    animation: fade 0.15s ease;
  }
  .dialog {
    width: 440px;
    max-width: calc(100vw - 32px);
    max-height: calc(100vh - 32px);
    display: flex;
    flex-direction: column;
    gap: 12px;
    padding: 18px 20px;
    background: var(--surface-2);
    border: 1px solid var(--line-strong);
    border-radius: 12px;
    box-shadow: var(--shadow);
    user-select: text;
  }
  .hero { display: flex; flex-direction: column; align-items: center; gap: 4px; text-align: center; }
  .hero img { display: block; margin-bottom: 4px; }
  .hero h2 { font-size: 24px; font-weight: 700; }
  .badge {
    background: var(--accent);
    color: var(--accent-ink);
    font-size: 12px;
    font-weight: 600;
    padding: 3px 10px;
    border-radius: 10px;
  }
  .desc { margin: 4px 0 0; }
  .dim { font-size: 12px; color: var(--muted); }

  .maker {
    display: flex;
    align-items: center;
    gap: 14px;
    width: 100%;
    padding: 14px;
    text-align: left;
    background: var(--ink);
    border: 1px solid color-mix(in srgb, var(--lime) 35%, transparent);
    border-radius: 12px;
    color: #fff;
  }
  .maker:hover { background: var(--ink); border-color: color-mix(in srgb, var(--lime) 70%, transparent); }
  .maker img { flex: none; }
  .maker-text { display: flex; flex-direction: column; gap: 1px; }
  .made-by { font-size: 11px; font-weight: 700; letter-spacing: 0.5px; color: color-mix(in srgb, var(--lime) 80%, transparent); }
  .wordmark { font-size: 22px; font-weight: 700; line-height: 1.2; }
  .root { color: #fff; }
  .labs { color: var(--lime); }
  .claim { font-size: 12px; color: #bebebe; }
  .site { margin-top: 2px; color: var(--lime); text-decoration: underline; }

  .licence { display: flex; flex-direction: column; align-items: center; gap: 2px; text-align: center; }
  .donate { display: flex; align-items: center; gap: 12px; }

  details { border-top: 1px solid var(--line); padding-top: 10px; }
  summary { cursor: pointer; font-weight: 600; font-size: 13px; }
  summary:hover { color: var(--accent); }
  ul { margin: 8px 0 0; padding-left: 18px; display: flex; flex-direction: column; gap: 4px; font-size: 12px; color: var(--muted); }
  .lic { display: flex; flex-direction: column; gap: 8px; margin-top: 8px; font-size: 12px; }
  .lic-item { border-top: 1px solid var(--line); padding-top: 6px; }
  .strong { font-weight: 600; }

  .actions { display: flex; justify-content: flex-end; }
  @keyframes fade { from { opacity: 0; } to { opacity: 1; } }
</style>
