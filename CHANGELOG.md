# Changelog

## 0.9.1

- macOS: the DMG is signed with the Developer ID certificate and notarized by Apple, so it
  opens without Gatekeeper warnings
- Linux: .rpm package for Fedora; the private ffmpeg lives in /usr/lib/dietlumina

## 0.9.0 — first public release

- Photos: JPEG recompression with jpegli, quality checked file by file with SSIMULACRA 2;
  Maximum, High and Medium levels; resize, metadata, progressive JPEG and colour options
- HEIC → JPG conversion with EXIF, orientation and sRGB colour
- Videos: MP4/MOV to HEVC with the system or graphics-card encoder, bitrate chosen with VMAF
- Automations: watched folders processed by a background agent, even with the app closed
- Statistics, exportable log, `dlumina` command line
- Italian and English interface, native menus and notifications included; dark and light themes
- New app icon; About window with credits and licence
- Released as free software under the GNU GPL v3 or later
