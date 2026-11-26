<script lang="ts">
  import * as Svc from '../../wailsjs/go/main/Service'
  import type { config } from '../../wailsjs/go/models'
  import { t } from '../lib/i18n.svelte'
  import { shortPath } from '../lib/format'

  let { out, onchange, requireFolder = false }: { out: config.Output; onchange: () => void; requireFolder?: boolean } = $props()

  async function pick() {
    const d = await Svc.PickFolder(t('dest.choose'))
    if (d) {
      out.folder = d
      onchange()
    }
  }
</script>

<div class="grid">
  <label for="om">{t('dest.label')}</label>
  <select id="om" bind:value={out.mode} {onchange}>
    <option value="replace">{t('dest.replace')}</option>
    <option value="folder">{t('dest.folder')}</option>
    <option value="suffix">{t('dest.suffix')}</option>
  </select>

  {#if out.mode === 'folder'}
    <span></span>
    <div class="row">
      <button onclick={pick}>{t('dest.choose')}</button>
      <span class="mono" class:faint={!out.folder} class:warn={requireFolder && !out.folder} title={out.folder}>
        {out.folder ? shortPath(out.folder, 44) : t('dest.none')}
      </span>
    </div>
    <span></span>
    <label class="check"><input type="checkbox" bind:checked={out.keepStructure} {onchange} /> {t('set.structure')}</label>
  {:else if out.mode === 'suffix'}
    <span></span>
    <input type="text" bind:value={out.suffix} {onchange} style="width:100px" aria-label="suffix" />
  {/if}

  {#if out.mode !== 'replace'}
    <label for="cf">{t('set.conflict')}</label>
    <select id="cf" bind:value={out.conflict} {onchange}>
      {#each [0, 1, 2] as c}<option value={c}>{t('set.conflict.' + c)}</option>{/each}
    </select>
  {/if}

  {#if out.mode === 'replace'}
    <label for="ho">{t('set.heicOriginal')}</label>
    <select id="ho" bind:value={out.heicOriginal} {onchange}>
      <option value="keep">{t('set.heicOriginal.keep')}</option>
      <option value="trash">{t('set.heicOriginal.trash')}</option>
    </select>
  {/if}

  <label for="je">{t('set.jpegExt')}</label>
  <select id="je" bind:value={out.jpegExt} {onchange}>
    <option value=".jpg">.jpg</option>
    <option value=".jpeg">.jpeg</option>
  </select>
</div>

<style>
  .grid { display: grid; grid-template-columns: 220px 1fr; gap: 10px 16px; align-items: center; justify-items: start; }
  .check { display: flex; gap: 8px; align-items: center; }
  .warn { color: var(--danger); }
</style>
