# Third-party notices

Diet Lumina includes or uses the following third-party software. Full license texts are
shipped in the `licenses/` folder of every package (macOS: `Diet Lumina.app/Contents/Resources/licenses`).

## Statically linked (permissive licenses)

| Component | Version | License | Source |
|---|---|---|---|
| jpegli | git c7d342c2 | BSD-3-Clause (+ PATENTS grant) | https://github.com/google/jpegli |
| SSIMULACRA 2 — ported into `core/src/ssim2.cc` | libjxl `tools/ssimulacra2.cc` | BSD-3-Clause | https://github.com/libjxl/libjxl |
| Highway | 1.4.0 | Apache-2.0 or BSD-3-Clause | https://github.com/google/highway |
| libjpeg-turbo | 3.2.1 | IJG, BSD-3-Clause, zlib | https://libjpeg-turbo.org |
| Little CMS | 2.20 | MIT | https://www.littlecms.com |
| Go standard library, golang.org/x/sys | Go 1.26 | BSD-3-Clause | https://go.dev |
| Wails | 2.17.1 | MIT | https://wails.io |
| bbolt | 1.4 | MIT | https://github.com/etcd-io/bbolt |
| fsnotify | 1.10 | BSD-3-Clause | https://github.com/fsnotify/fsnotify |
| lumberjack | 2.2 | MIT | https://github.com/natefinch/lumberjack |
| Svelte (compiled into the UI) | 5 | MIT | https://svelte.dev |

The SSIMULACRA 2 metric in `core/src/ssim2.cc` is a port of the reference implementation
from the JPEG XL project. Copyright (c) the JPEG XL Project Authors. All rights reserved.
Redistribution and use in source and binary forms, with or without modification, are
permitted under the terms of the BSD 3-Clause license (see `licenses/jpegli-LICENSE.txt`,
same license text).

## Dynamically linked (LGPL)

| Component | Version | License | Source |
|---|---|---|---|
| libheif | 1.23.7 | LGPL-3.0-or-later | https://github.com/strukturag/libheif/releases/tag/v1.23.7 |
| libde265 | 1.1.3 | LGPL-3.0-or-later | https://github.com/strukturag/libde265/releases/tag/v1.1.3 |

These libraries are shipped unmodified as separate shared libraries
(macOS: `Contents/Frameworks/libheif.1.dylib`, `libde265.0.dylib`; Windows: DLLs next to
the executable; Linux: `usr/lib` inside the AppImage). You may replace them with your own
compatible builds. The exact build configuration is in `packaging/deps/build-deps.sh` of the
Diet Lumina source repository. libheif is built with the libde265 decoder only; no
encoders or other codecs are enabled.

## Separate programs

| Component | License | Notes |
|---|---|---|
| FFmpeg (`ffmpeg`, `ffprobe`) | LGPL-2.1-or-later | Run as separate processes, never linked. Bundled builds are configured with `--disable-gpl --disable-nonfree` (see `packaging/deps/build-ffmpeg.sh`). Source: https://ffmpeg.org/download.html |
| libvmaf (inside the bundled FFmpeg, when present) | BSD-2-Clause-Patent | https://github.com/Netflix/vmaf |

## Not used

No GPL or AGPL code is linked into Diet Lumina. Video encoding uses only the encoders
built into the operating system or GPU drivers (VideoToolbox, NVENC, Quick Sync, AMF,
Media Foundation, VA-API), never x264 or x265.
