# Third-party notices

Diet Lumina is Copyright © 2026 Rootlabs and is licensed under the GNU General Public License,
version 3 or (at your option) any later version (see `LICENSE`).

It includes or uses the third-party software listed below. Every licence is compatible with
GPL-3.0-or-later. Full licence texts are shipped in the `licenses/` folder of every package
(macOS: `Diet Lumina.app/Contents/Resources/licenses`; Windows: `licenses` in the installation
folder; Linux: `share/doc/dietlumina/licenses`).

The Rootlabs name and logo (`app/frontend/src/assets/rootlabs.png`) are trademarks of Rootlabs and
are not licensed under the GPL (GPL-3.0 section 7(e)).

## Statically linked (permissive licences)

| Component | Version | Licence | Source |
|---|---|---|---|
| jpegli | git c7d342c2 | BSD-3-Clause (+ PATENTS grant) | https://github.com/google/jpegli |
| SSIMULACRA 2 — ported into `core/src/ssim2.cc` | libjxl `tools/ssimulacra2.cc` | BSD-3-Clause | https://github.com/libjxl/libjxl |
| Highway | 1.4.0 | Apache-2.0 or BSD-3-Clause | https://github.com/google/highway |
| libjpeg-turbo | 3.2.1 | IJG, BSD-3-Clause, zlib | https://libjpeg-turbo.org |
| Little CMS | 2.20 | MIT | https://www.littlecms.com |
| Go standard library, golang.org/x/sys | Go 1.26 | BSD-3-Clause | https://go.dev |
| Wails | 2.17.1 | MIT | https://wails.io |
| go-webview2 (Windows only) | 1.0.22 | MIT, loader ISC | https://github.com/wailsapp/go-webview2 |
| go-ansi-parser, slicer, u (Wails dependencies) | 1.6.1, 1.6.0, 1.1.1 | MIT | https://github.com/leaanthony |
| pkg/errors (Wails dependency) | 0.9.1 | BSD-2-Clause | https://github.com/pkg/errors |
| uniseg (Wails dependency) | 0.4.7 | MIT | https://github.com/rivo/uniseg |
| bbolt | 1.5.0 | MIT | https://github.com/etcd-io/bbolt |
| fsnotify | 1.10.1 | BSD-3-Clause | https://github.com/fsnotify/fsnotify |
| lumberjack | 2.2.1 | MIT | https://github.com/natefinch/lumberjack |
| Svelte (compiled into the UI) | 5 | MIT | https://svelte.dev |
| MinGW-w64 GCC runtime: libstdc++, libgcc, winpthreads (Windows only) | GCC 16 | GPL-3.0 with GCC Runtime Library Exception; winpthreads MIT/BSD | https://www.mingw-w64.org |
| zlib (Windows only, `libz-1.dll`) | 1.3 | zlib | https://zlib.net |

The SSIMULACRA 2 metric in `core/src/ssim2.cc` is a port of the reference implementation
from the JPEG XL project. Copyright (c) the JPEG XL Project Authors. All rights reserved.
Redistribution and use in source and binary forms, with or without modification, are
permitted under the terms of the BSD 3-Clause license (see `licenses/jpegli-LICENSE.txt`,
same license text).

## Dynamically linked (LGPL)

| Component | Version | Licence | Source |
|---|---|---|---|
| libheif | 1.23.7 | LGPL-3.0-or-later | https://github.com/strukturag/libheif/releases/tag/v1.23.7 |
| libde265 | 1.1.3 | LGPL-3.0-or-later | https://github.com/strukturag/libde265/releases/tag/v1.1.3 |

These libraries are shipped unmodified as separate shared libraries
(macOS: `Contents/Frameworks/libheif.1.dylib`, `libde265.0.dylib`; Windows: DLLs next to
the executable; Linux: `lib/dietlumina` in the .tar.gz folder, `/usr/lib/dietlumina` with the
.deb). You may replace them with your own compatible builds. Their exact sources are in
`packaging/deps/sources` and the build configuration in `packaging/deps/build-deps.sh` of the
Diet Lumina source repository. libheif is built with the libde265 decoder only; no encoders
or other codecs are enabled.

## Separate programs

| Component | Licence | Notes |
|---|---|---|
| FFmpeg (`ffmpeg`, `ffprobe`) | LGPL-2.1-or-later | Run as separate processes, never linked. Bundled builds are configured with `--disable-gpl --disable-nonfree --disable-version3` (see `packaging/deps/build-ffmpeg.sh`); sources in `packaging/deps/sources`. |
| libvmaf (inside the bundled FFmpeg) | BSD-2-Clause-Patent | https://github.com/Netflix/vmaf |
| nv-codec-headers (inside the bundled FFmpeg, Linux and Windows) | MIT | Headers only: NVENC is loaded from the NVIDIA driver at run time. https://github.com/FFmpeg/nv-codec-headers |
| AMF headers (inside the bundled FFmpeg, Windows) | MIT | Headers only: AMF is loaded from the AMD driver at run time. https://github.com/GPUOpen-LibrariesAndSDKs/AMF |
| libvpl dispatcher (inside the bundled FFmpeg, Windows) | MIT | Quick Sync; the Intel runtime comes with the driver. https://github.com/intel/libvpl |

Video encoding uses only the encoders built into the operating system or GPU drivers
(VideoToolbox, NVENC, Quick Sync, AMF, Media Foundation, VA-API), never x264 or x265.

## Test data

`core/tests/data/sample.jpg` and `sample.heic` are made from *Parrots* (kodim23) of the Kodak
Lossless True Color Image Suite, released by Eastman Kodak for unrestricted use.
