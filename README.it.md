<p align="center">
  <img src="design/icon-256.png" alt="Diet Lumina" width="128" height="128">
</p>

<h1 align="center">Diet Lumina</h1>

<p align="center">
  <strong>Foto e video più leggeri, con lo stesso aspetto. Converte anche gli HEIC in JPG.</strong><br>
  macOS · Windows · Linux — gratuita, open source, tutto resta sul tuo computer.
</p>

<p align="center">
  <a href="README.md">English</a> ·
  <a href="#scarica"><strong>Scarica</strong></a> ·
  <a href="#funzioni">Funzioni</a> ·
  <a href="#come-funziona">Come funziona</a> ·
  <a href="#compilare">Compilare</a> ·
  <a href="#riga-di-comando">Riga di comando</a> ·
  <a href="#licenza">Licenza</a>
</p>

---

Diet Lumina è per chi ha il disco, il backup del telefono o il sito pieni di foto pesanti. Trascina
foto, video o cartelle nella finestra: ogni file viene ricompresso alla **dimensione più piccola che
mantiene lo stesso aspetto**, verificata con una metrica percettiva. Se un file non si può ridurre
senza perdere qualità, l'originale resta com'è. Al livello consigliato i JPEG della fotocamera
diventano in genere **più leggeri del 55–65%**. Nessun account, nessun caricamento, nessuna telemetria.

![Ottimizza](docs/screenshots/it-optimize.jpg)

## Scarica

**[⬇ Scarica l'ultima versione](https://github.com/mcrescentini/lumina-diet/releases/latest)**

| Sistema | File da scaricare |
|:--|:--|
| macOS 13 o successivo (Apple silicon e Intel) | `DietLumina-…-macos-universal.dmg` |
| Windows 10/11 (64 bit) | `DietLumina-…-windows-x64-setup.exe` (installazione, senza diritti di amministratore) o `…-portable.zip` |
| Ubuntu, Debian, Mint | `dietlumina_…_amd64.deb` (o `arm64`) |
| Fedora e derivate | `dietlumina-…-1.x86_64.rpm` (o `aarch64`) |
| Altri Linux (glibc 2.35 o successiva) | `dietlumina-…-linux-amd64.tar.gz` (o `arm64`): estrai ed esegui `./install.sh` |

I pacchetti potrebbero non essere firmati. La prima volta che apri Diet Lumina:
- **macOS**: se viene bloccata, vai in *Impostazioni di Sistema → Privacy e sicurezza* e fai clic su
  **Apri comunque**.
- **Windows**: sull'avviso di SmartScreen fai clic su **Ulteriori informazioni → Esegui comunque**.

Tutto quello che serve all'app è dentro il pacchetto: il motore, le librerie HEIC e FFmpeg.

## Funzioni

**Foto**
- Ricomprime i JPEG con [jpegli](https://github.com/google/jpegli), scegliendo **file per file** la
  compressione più forte che mantiene la qualità percettiva (SSIMULACRA 2) sopra il livello scelto
- Tre livelli: **Massima** (archivio, stampa, ritocco), **Alta** (consigliata, identica a visione
  normale), **Media** (web, email, condivisione)
- Salta i file già ottimizzati, già molto compressi o che risparmierebbero troppo poco; le foto con
  mappe HDR o di profondità restano intatte, se non chiedi altrimenti
- Ridimensionamento facoltativo (percentuale, lato lungo, riquadro, megapixel), metadati mantenuti o
  rimossi (tutti o solo la posizione GPS), JPEG progressivo, conversione in sRGB

**HEIC → JPG**
- Le foto HEIC di iPhone e di altre fotocamere diventano JPG ottimizzati che si aprono ovunque
- EXIF conservati, orientamento applicato, colore convertito in sRGB; l'HEIC originale resta o va nel
  Cestino

**Video**
- MP4 e MOV ricodificati in HEVC (H.265) con il codificatore del sistema o della scheda grafica
  (VideoToolbox, NVENC, Quick Sync, AMF, Media Foundation, VA-API)
- Bitrate scelto misurando la qualità con [VMAF](https://github.com/Netflix/vmaf)

![Risultato](docs/screenshots/it-result.jpg)

**Dove finiscono i risultati**
- **Al posto degli originali**: gli originali vanno nel Cestino, quindi si possono recuperare
- **In una cartella**: sottocartelle ricreate, copiati anche i file saltati
- **Accanto agli originali** con un suffisso, per esempio `foto_dl.jpg`
- Date e permessi dei file conservati; nomi già esistenti rinominati, sovrascritti o saltati

**Automazioni**
- Cartelle sorvegliate: un piccolo programma in background alleggerisce le nuove foto e i nuovi video
  appena sono stati scritti del tutto, **anche ad app chiusa**, e parte all'accesso
- Una regola per cartella, con i propri tipi di file, qualità e destinazione; pausa e ripresa in
  qualsiasi momento

![Automazioni](docs/screenshots/it-automations.jpg)

**Statistiche**
- Spazio risparmiato oggi, nell'app e dalle automazioni, con l'attività recente e un registro esportabile

![Statistiche](docs/screenshots/it-stats.jpg)

**E inoltre**
- Riga di comando `dlumina` per script e flussi automatici
- Interfaccia in italiano e in inglese, tema scuro e chiaro, notifica e suono a fine lavoro

![Impostazioni](docs/screenshots/it-settings.jpg)

![Tema chiaro](docs/screenshots/it-light.jpg)

## Come funziona

Per ogni foto il motore:
1. decodifica l'originale come fanno i visualizzatori comuni, applicando profilo colore,
   orientamento ed eventuale ridimensionamento;
2. cerca rapidamente la distanza di jpegli su un mosaico di tasselli rappresentativi, poi verifica il
   risultato sull'**immagine intera** e lo corregge se serve;
3. scrive il nuovo file solo se il punteggio SSIMULACRA 2 resta sopra l'obiettivo del livello scelto
   e se risparmia abbastanza spazio; altrimenti l'originale resta com'è.

| Livello | Obiettivo SSIMULACRA 2 | Risparmio mediano sui JPEG da fotocamera |
|:--|:--|:--|
| Massima | 88,5 | ~33% |
| **Alta** (predefinito) | 85,5 | ~58% |
| Media | 81 | ~75% |

Misurato su 10 foto da fotocamera da 12–24 MP. I file vengono scritti in un file
temporaneo e poi rinominati, così un'interruzione non lascia mai una foto scritta a metà.

## Compilare

Il repository contiene **tutto il codice** che finisce nell'app: il motore, jpegli e i sorgenti a
versione fissata di tutte le librerie (in Git LFS). Installa [Git LFS](https://git-lfs.com) prima del
clone.

```sh
git clone https://github.com/mcrescentini/lumina-diet.git && cd lumina-diet
make mac       # Mac Apple silicon -> dist/DietLumina-<ver>-macos-universal.dmg
make linux     # qualsiasi computer con Docker -> dist/ .tar.gz, .deb e .rpm per amd64 e arm64
make deps && make && make test && (cd app && wails dev)   # sviluppo
```

Strumenti necessari su Mac: `xcode-select --install`, `brew install cmake ninja pkg-config meson nasm go node`
e `go install github.com/wailsapp/wails/v2/cmd/wails@v2.17.1`. I test del motore richiedono anche
`brew install googletest`. Homebrew fornisce solo gli strumenti di compilazione: nessuna libreria di
Homebrew finisce nell'app.

| Cartella | Contenuto |
|:--|:--|
| `core/` | Motore C++20 con API C (`core/include/dlumina/dlumina.h`), test, fuzzing |
| `go/` | Binding cgo, pipeline dei file, agente in background, IPC, video (FFmpeg), archivio stato |
| `cmd/` | `dlumina` (riga di comando) e `dlumina-agent` (programma in background) |
| `app/` | App desktop: Wails (Go) + Svelte 5 |
| `packaging/` | Dipendenze di rilascio e pacchetti per i tre sistemi |
| `tools/screenshots/` | Rigenera gli screenshot di questo README |

## Riga di comando

```sh
dlumina optimize --out ~/Leggere ~/Immagini/Viaggio
dlumina optimize --replace --level medium --resize 2048 foto.jpg
dlumina convert --suffix _jpg ~/Download/*.HEIC
dlumina optimize --videos --out ~/VideoLeggeri ~/Filmati
dlumina compare originale.jpg risultato.jpg   # punteggio SSIMULACRA 2, 100 = identico
dlumina stats                                 # risparmio totale
```

`dlumina optimize -h` elenca tutte le opzioni (i messaggi del comando sono in inglese). Codici di
uscita: 0 ok, 1 alcuni file non riusciti, 2 errore grave, 130 interrotto.

## Stato del progetto

Versione 0.9: tutte le funzioni elencate sono implementate e coperte da test automatici (motore,
pipeline, agente, video). Le modifiche tra le versioni sono in [CHANGELOG.md](CHANGELOG.md).

## Riconoscimenti

- [jpegli](https://github.com/google/jpegli) e [SSIMULACRA 2](https://github.com/libjxl/libjxl) del
  progetto JPEG XL, [libjpeg-turbo](https://libjpeg-turbo.org), [Little CMS](https://www.littlecms.com)
  e [Highway](https://github.com/google/highway)
- [libheif](https://github.com/strukturag/libheif) e [libde265](https://github.com/strukturag/libde265)
  per gli HEIC, [FFmpeg](https://ffmpeg.org) e [VMAF](https://github.com/Netflix/vmaf) per i video
- [Wails](https://wails.io) e [Svelte](https://svelte.dev) per l'interfaccia, e le altre librerie
  elencate in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)
- Foto di prova: *Parrots* della Kodak Lossless True Color Image Suite

## Licenza

Realizzata da [Rootlabs](https://rootlabs.it/). Copyright © 2026 Rootlabs.

Diet Lumina è software libero: puoi ridistribuirlo e modificarlo secondo i termini della
[GNU General Public License](LICENSE), versione 3 o (a tua scelta) successiva. È fornito senza alcuna
garanzia.

Le librerie incluse mantengono la propria licenza (BSD, MIT, Apache-2.0, LGPL), tutte compatibili con
la GPL: vedi [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Le librerie LGPL (libheif, libde265)
sono librerie condivise separate e sostituibili; FFmpeg è un programma separato, compilato senza parti
GPL o non libere.

Il nome e il logo Rootlabs sono marchi di Rootlabs: come consentito dalla sezione 7(e) della GPL, la
licenza non dà diritti sul loro uso (le versioni derivate non possono presentarsi come realizzate da Rootlabs).

I nomi HEIC, HEVC e degli altri formati sono citati solo per indicare la compatibilità dei file.
