// Third-party components shipped with Diet Lumina (summary; full texts in
// THIRD_PARTY_NOTICES.md inside the installed package).

// Self-managed donation page. Empty hides the button until it is configured.
export const DONATE_URL = ''

export interface Notice {
  name: string
  license: string
  copyright: string
  url?: string
}

export const NOTICES: Notice[] = [
  { name: 'jpegli (libjxl)', license: 'BSD-3-Clause', copyright: 'Copyright (c) the JPEG XL Project Authors', url: 'https://github.com/google/jpegli' },
  { name: 'SSIMULACRA 2 (port)', license: 'BSD-3-Clause', copyright: 'Copyright (c) the JPEG XL Project Authors', url: 'https://github.com/libjxl/libjxl' },
  { name: 'Highway', license: 'Apache-2.0 / BSD-3-Clause', copyright: 'Copyright Google LLC', url: 'https://github.com/google/highway' },
  { name: 'libjpeg-turbo', license: 'IJG / BSD-3-Clause / zlib', copyright: 'Copyright (C) libjpeg-turbo authors, Independent JPEG Group', url: 'https://libjpeg-turbo.org' },
  { name: 'Little CMS', license: 'MIT', copyright: 'Copyright (c) Marti Maria Saguer', url: 'https://www.littlecms.com' },
  { name: 'libheif', license: 'LGPL-3.0 (dynamically linked)', copyright: 'Copyright (c) struktur AG, Dirk Farin', url: 'https://github.com/strukturag/libheif' },
  { name: 'libde265', license: 'LGPL-3.0 (dynamically linked)', copyright: 'Copyright (c) struktur AG, Dirk Farin', url: 'https://github.com/strukturag/libde265' },
  { name: 'FFmpeg (separate program, LGPL build)', license: 'LGPL-2.1+', copyright: 'Copyright (c) the FFmpeg developers', url: 'https://ffmpeg.org' },
  { name: 'Wails', license: 'MIT', copyright: 'Copyright (c) Lea Anthony', url: 'https://wails.io' },
  { name: 'Svelte', license: 'MIT', copyright: 'Copyright (c) Svelte contributors', url: 'https://svelte.dev' },
  { name: 'bbolt', license: 'MIT', copyright: 'Copyright (c) Ben Johnson, etcd authors', url: 'https://github.com/etcd-io/bbolt' },
  { name: 'fsnotify', license: 'BSD-3-Clause', copyright: 'Copyright (c) The Go Authors, fsnotify Authors', url: 'https://github.com/fsnotify/fsnotify' },
  { name: 'lumberjack', license: 'MIT', copyright: 'Copyright (c) Nate Finch', url: 'https://github.com/natefinch/lumberjack' },
  { name: 'Go standard library, golang.org/x/*', license: 'BSD-3-Clause', copyright: 'Copyright (c) The Go Authors', url: 'https://go.dev' },
]
