<p align="center">
  <img src="design/icon-256.png" alt="Diet Lumina" width="128" height="128">
</p>

<h1 align="center">Diet Lumina</h1>

<p align="center">
  <strong>Lighter photos and videos, same look. Also converts HEIC to JPG.</strong><br>
  macOS · Windows · Linux — free, open source, everything stays on your computer.
</p>

<p align="center">
  <a href="README.it.md">Italiano</a> ·
  <a href="#download"><strong>Download</strong></a> ·
  <a href="#features">Features</a> ·
  <a href="#how-it-works">How it works</a> ·
  <a href="#build">Build</a> ·
  <a href="#command-line">Command line</a> ·
  <a href="#licence">Licence</a>
</p>

---

Diet Lumina is for anyone whose disk, phone backup or website is full of heavy photos. Drop photos,
videos or folders on the window: every file is recompressed to the **smallest size that still looks
the same**, checked with a perceptual metric. When a file cannot get smaller without losing quality,
the original is left untouched. Camera JPEGs typically get **55–65% lighter** at the recommended
level. No account, no upload, no telemetry.

![Optimize](docs/screenshots/en-optimize.jpg)

## Download

**[⬇ Download the latest version](https://github.com/mcrescentini/lumina-diet/releases/latest)**

| System | File to download |
|:--|:--|
| macOS 13 or later (Apple silicon and Intel) | `DietLumina-…-macos-universal.dmg` |
| Windows 10/11 (64-bit) | `DietLumina-…-windows-x64-setup.exe` (installer, no admin rights) or `…-portable.zip` |
| Ubuntu, Debian, Mint | `dietlumina_…_amd64.deb` (or `arm64`) |
| Fedora and derivatives | `dietlumina-…-1.x86_64.rpm` (or `aarch64`) |
| Other Linux (glibc 2.35 or later) | `dietlumina-…-linux-amd64.tar.gz` (or `arm64`): unpack and run `./install.sh` |

The packages may not be code-signed. The first time you open Diet Lumina:
- **macOS**: if it is blocked, go to *System Settings → Privacy & Security* and click **Open Anyway**.
- **Windows**: on the SmartScreen warning click **More info → Run anyway**.

Everything the app needs is inside the package: the engine, the HEIC libraries and FFmpeg.

## Features

**Photos**
- Recompresses JPEGs with [jpegli](https://github.com/google/jpegli), choosing **file by file** the
  strongest compression that keeps the perceptual quality (SSIMULACRA 2) above the chosen level
- Three levels: **Maximum** (archive, print, editing), **High** (recommended, identical at normal
  viewing), **Medium** (web, email, sharing)
- Skips files that are already optimized, already heavily compressed, or that would save too little;
  photos with HDR gain maps or depth maps are left alone unless you ask otherwise
- Optional resize (percentage, long edge, box, megapixels), metadata kept or stripped (all or just the
  GPS position), progressive JPEG, conversion to sRGB

**HEIC → JPG**
- HEIC photos from iPhone and other cameras become optimized JPGs that open everywhere
- EXIF kept, orientation applied, colour converted to sRGB; original HEIC kept or moved to the Trash

**Videos**
- MP4 and MOV re-encoded to HEVC (H.265) with the encoder built into the system or the graphics card
  (VideoToolbox, NVENC, Quick Sync, AMF, Media Foundation, VA-API)
- Bitrate chosen by measuring the quality with [VMAF](https://github.com/Netflix/vmaf)

![Result](docs/screenshots/en-result.jpg)

**Where the results go**
- **Replace the originals**: the originals go to the Trash / Recycle Bin, so they can be recovered
- **In a folder**: sub-folders recreated, skipped files copied too
- **Next to the originals** with a suffix, e.g. `photo_dl.jpg`
- File dates and permissions are preserved; name conflicts renamed, overwritten or skipped

**Automations**
- Watch folders: a small background program lightens new photos and videos as soon as they are
  fully written, **even when the app is closed**, and starts at login
- One rule per folder, with its own file types, quality and destination; pause and resume at any time

![Automations](docs/screenshots/en-automations.jpg)

**Statistics**
- Space saved today, in the app and by the automations, with the recent activity and an exportable log

![Statistics](docs/screenshots/en-stats.jpg)

**And also**
- `dlumina` command line for scripts and automated workflows
- Italian and English interface, dark and light themes, notification and sound when finished

![Settings](docs/screenshots/en-settings.jpg)

![Light theme](docs/screenshots/en-light.jpg)

## How it works

For every photo the engine:
1. decodes the original as common viewers do, applying colour profile, orientation and any resize;
2. searches the jpegli distance quickly on a mosaic of representative tiles, then verifies the
   result on the **whole image** and corrects it if needed;
3. writes the new file only if its SSIMULACRA 2 score stays above the target of the chosen level
   and it saves enough space; otherwise the original stays as it is.

| Level | SSIMULACRA 2 target | Median saving on camera JPEGs |
|:--|:--|:--|
| Maximum | 88.5 | ~33% |
| **High** (default) | 85.5 | ~58% |
| Medium | 81 | ~75% |

Measured on 10 camera photos of 12–24 MP. Files are written to a temporary file
and then renamed, so an interruption never leaves a half-written photo.

## Build

The repository contains **all the code** that ends up in the app: the engine, jpegli and the
fixed-version sources of every library (in Git LFS). Install [Git LFS](https://git-lfs.com) before
cloning.

```sh
git clone https://github.com/mcrescentini/lumina-diet.git && cd lumina-diet
make mac       # Apple silicon Mac -> dist/DietLumina-<ver>-macos-universal.dmg
make linux     # any computer with Docker -> dist/ .tar.gz, .deb and .rpm for amd64 and arm64
make deps && make && make test && (cd app && wails dev)   # development
```

Tools needed on a Mac: `xcode-select --install`, `brew install cmake ninja pkg-config meson nasm go node`
and `go install github.com/wailsapp/wails/v2/cmd/wails@v2.17.1`. The engine tests also need
`brew install googletest`. Homebrew provides only the build tools: no Homebrew library ends up in
the app.

| Folder | Contents |
|:--|:--|
| `core/` | C++20 engine with a C API (`core/include/dlumina/dlumina.h`), tests, fuzzing |
| `go/` | cgo binding, file pipeline, background agent, IPC, video (FFmpeg), state store |
| `cmd/` | `dlumina` (command line) and `dlumina-agent` (background program) |
| `app/` | Desktop app: Wails (Go) + Svelte 5 |
| `packaging/` | Release dependencies and packages for the three systems |
| `tools/screenshots/` | Regenerates the screenshots in this README |

## Command line

```sh
dlumina optimize --out ~/Lighter ~/Pictures/Trip
dlumina optimize --replace --level medium --resize 2048 photo.jpg
dlumina convert --suffix _jpg ~/Downloads/*.HEIC
dlumina optimize --videos --out ~/LighterVideos ~/Movies
dlumina compare original.jpg result.jpg      # SSIMULACRA 2 score, 100 = identical
dlumina stats                                # total savings
```

`dlumina optimize -h` lists every option. Exit codes: 0 ok, 1 some files failed, 2 fatal error,
130 interrupted.

## Project status

Version 0.9: every feature listed is implemented and covered by automated tests (engine, pipeline,
agent, video). Changes between versions: [CHANGELOG.md](CHANGELOG.md).

## Acknowledgements

- [jpegli](https://github.com/google/jpegli) and [SSIMULACRA 2](https://github.com/libjxl/libjxl)
  from the JPEG XL project, [libjpeg-turbo](https://libjpeg-turbo.org),
  [Little CMS](https://www.littlecms.com) and [Highway](https://github.com/google/highway)
- [libheif](https://github.com/strukturag/libheif) and [libde265](https://github.com/strukturag/libde265)
  for HEIC, [FFmpeg](https://ffmpeg.org) and [VMAF](https://github.com/Netflix/vmaf) for videos
- [Wails](https://wails.io) and [Svelte](https://svelte.dev) for the interface, and the other
  libraries listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)
- Test photo: *Parrots* from the Kodak Lossless True Color Image Suite

## Licence

Made by [Rootlabs](https://rootlabs.it/). Copyright © 2026 Rootlabs.

Diet Lumina is free software: you can redistribute it and/or modify it under the terms of the
[GNU General Public License](LICENSE), version 3 or (at your option) any later version. It comes with
no warranty.

The bundled libraries keep their own licences (BSD, MIT, Apache-2.0, LGPL), all compatible with the
GPL: see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The LGPL libraries (libheif, libde265) are
separate shared libraries you can replace; FFmpeg is a separate program, built without GPL or
non-free parts.

The Rootlabs name and logo are trademarks of Rootlabs: as allowed by section 7(e) of the GPL, the licence
does not grant rights to use them (forks must not present themselves as made by Rootlabs).

HEIC, HEVC and other format names are used only to describe file compatibility.
