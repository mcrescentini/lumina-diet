# Diet Lumina

Foto e video più leggeri, con lo stesso aspetto. Converte anche gli HEIC in JPG.
Gratuita, tutto in locale. macOS · Windows · Linux.

- **Foto**: ricomprime i JPEG con jpegli scegliendo, file per file, la compressione più forte
  che mantiene la qualità percettiva (SSIMULACRA 2) sopra la soglia del livello scelto.
  Risparmio tipico a livello *Alta*: circa 55–65% sulle foto della fotocamera.
- **HEIC → JPG**: JPG ottimizzati, EXIF conservati, orientamento applicato, colore in sRGB.
- **Video**: MP4/MOV in HEVC con gli encoder del sistema, bitrate scelto con VMAF.
- **Automazioni**: cartelle sorvegliate da un agente in background, anche ad app chiusa.
- **CLI** `dlumina` per script e flussi automatici.

## Struttura

| Cartella | Contenuto |
|---|---|
| `core/` | Motore C++20, API C (`core/include/dlumina/dlumina.h`), test, fuzz |
| `go/` | Binding cgo, pipeline file, agente, IPC, video (ffmpeg), archivio stato |
| `cmd/` | `dlumina` (CLI) e `dlumina-agent` |
| `app/` | App desktop Wails (Go + Svelte 5) |
| `packaging/` | Dipendenze di rilascio e pacchetti per i tre sistemi |
| `roadmaps/` | Roadmap, decisioni (ADR), benchmark |
| `docs/` | Guida utente e guida per sviluppatori |

## Compilare per sviluppo (macOS)

```sh
brew install cmake ninja pkg-config highway little-cms2 googletest jpeg-turbo libheif ffmpeg node
go install github.com/wailsapp/wails/v2/cmd/wails@v2.17.1
git submodule update --init third_party/jpegli
git -C third_party/jpegli submodule update --init --depth 1 third_party/libjpeg-turbo
make test                    # motore C++ + test Go
make go                      # CLI e agente in build/bin/
cd app && wails dev          # app con ricarica a caldo
```

Linux e Windows: vedi [`docs/DEVELOPING.md`](docs/DEVELOPING.md).

## Pacchetti di rilascio

```sh
packaging/deps/build-ffmpeg.sh                         # opzionale: ffmpeg LGPL da includere
FFMPEG_DIR=third_party/prefix/darwin-arm64/ffmpeg packaging/macos/package.sh
```

Gli script compilano le dipendenze dai sorgenti e rifiutano qualsiasi collegamento non
previsto. Dettagli: [`docs/DEVELOPING.md`](docs/DEVELOPING.md), licenze:
[`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).

## Documentazione

- [Guida utente](docs/USER_GUIDE.md) · [User guide (EN)](docs/USER_GUIDE.en.md)
- [Sviluppo e rilascio](docs/DEVELOPING.md)
- [Roadmap](roadmaps/ROADMAP.md) · [Decisioni](roadmaps/DECISIONS.md) · [Benchmark](roadmaps/BENCHMARK.md)
