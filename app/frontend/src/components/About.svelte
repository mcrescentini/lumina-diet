<script lang="ts">
  import { onMount } from 'svelte'
  import * as Svc from '../../wailsjs/go/main/Service'
  import type { main } from '../../wailsjs/go/models'
  import { t } from '../lib/i18n.svelte'
  import Logo from './Logo.svelte'
  import { DONATE_URL, NOTICES } from '../lib/notices'

  let info: main.InfoView | null = $state(null)
  let showLicenses = $state(false)
  onMount(async () => (info = await Svc.Info()))
</script>

<section class="page scroll">
  <div class="hero">
    <Logo size={54} />
    <h2>Diet Lumina</h2>
    <div class="muted">{t('about.tagline')}</div>
    {#if info}<div class="faint small">{t('about.version', { v: info.version, e: info.engine })} · {info.os}</div>{/if}
  </div>

  <div class="card">
    <p>{t('about.free')}</p>
    {#if DONATE_URL}<button class="primary" onclick={() => Svc.OpenURL(DONATE_URL)}>♥ {t('about.donate')}</button>{/if}
  </div>

  <div class="card">
    <p class="muted">{t('about.privacy')}</p>
    {#if info}
      <p class="small">
        {#if info.videoReady}{t('about.video.ok', { e: info.encoder })}{:else}<span class="faint">{t('about.video.no', { e: info.videoError })}</span>{/if}
      </p>
      <p class="small faint">{t('about.config')}: <span class="mono">{info.configDir}</span></p>
    {/if}
  </div>

  <div class="card">
    <button class="ghost" onclick={() => (showLicenses = !showLicenses)}>{showLicenses ? '▾' : '▸'} {t('about.licenses')}</button>
    {#if showLicenses}
      <div class="lic">
        {#each NOTICES as n}
          <div class="lic-item">
            <div class="strong">{n.name} <span class="faint small">— {n.license}</span></div>
            <div class="small muted">{n.copyright}</div>
            {#if n.url}<div class="small mono faint">{n.url}</div>{/if}
          </div>
        {/each}
      </div>
    {/if}
  </div>
</section>

<style>
  .page { flex: 1; padding: 24px; display: flex; flex-direction: column; gap: 14px; max-width: 720px; margin: 0 auto; width: 100%; }
  .hero { display: flex; flex-direction: column; align-items: center; gap: 6px; padding: 10px 0 6px; text-align: center; }
  .hero h2 { font-size: 24px; margin-top: 6px; }
  .small { font-size: 12px; }
  .strong { font-weight: 600; }
  p { margin: 0 0 10px; }
  .lic { display: flex; flex-direction: column; gap: 10px; margin-top: 10px; user-select: text; }
  .lic-item { border-top: 1px solid var(--line); padding-top: 8px; }
</style>
