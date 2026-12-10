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

## Compilare

Il clone contiene tutto: jpegli e i sorgenti di tutte le librerie (in LFS) sono nel repository.

```sh
make mac      # Mac Apple silicon -> dist/DietLumina-<ver>-macos-universal.dmg
make linux    # qualsiasi computer con Docker -> dist/ .tar.gz e .deb per amd64 e arm64
make && make test && (cd app && wails dev)   # sviluppo
```

Strumenti necessari e dettagli: [`docs/BUILDING.md`](docs/BUILDING.md). Licenze:
[`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).

## Documentazione

- [Guida utente](docs/USER_GUIDE.md) · [User guide (EN)](docs/USER_GUIDE.en.md)
- [Compilare da un clone](docs/BUILDING.md) · [Sviluppo e rilascio](docs/DEVELOPING.md)
- [Roadmap](roadmaps/ROADMAP.md) · [Decisioni](roadmaps/DECISIONS.md) · [Benchmark](roadmaps/BENCHMARK.md)
