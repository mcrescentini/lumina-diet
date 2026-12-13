Diet Lumina for Linux
=====================

Install (for your user, no root):   ./install.sh
Uninstall:                          ./install.sh --remove
Or without installing:              bin/dietlumina

The folder contains everything the app needs: engine, libheif/libde265, ffmpeg and
ffprobe. From the system it uses only what every Linux desktop app uses:
  - GTK 3 and WebKitGTK 4.1 for the window (Ubuntu/Debian: libwebkit2gtk-4.1-0; Fedora: webkit2gtk4.1)
  - libva for video encoding on the graphics card (comes with the drivers)
Minimum: glibc 2.35 (Ubuntu 22.04, Debian 12, Fedora 36 or later).

Video: HEVC encoding uses the graphics card (VA-API for Intel/AMD, NVENC for NVIDIA).
Without it photos work but videos do not.

Diet Lumina is free software by Rootlabs, licensed under the GNU GPL v3 or later:
see share/doc/dietlumina/LICENSE and THIRD_PARTY_NOTICES.md. Source code:
https://github.com/mcrescentini/lumina-diet
