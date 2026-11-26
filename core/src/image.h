// Diet Lumina — internal image model.
#ifndef DLUMINA_SRC_IMAGE_H_
#define DLUMINA_SRC_IMAGE_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace dl {

// Interleaved image, 1 (gray) or 3 (RGB) channels, 8 or 16 bits per sample.
// 16-bit samples use the full 0..65535 range, native endianness.
struct Image {
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t channels = 3;  // 1 or 3
  uint32_t bytes_per_sample = 1;  // 1 or 2
  std::vector<uint8_t> data;

  size_t row_bytes() const { return size_t(width) * channels * bytes_per_sample; }
  size_t pixel_count() const { return size_t(width) * height; }
  bool empty() const { return width == 0 || height == 0; }

  void Allocate(uint32_t w, uint32_t h, uint32_t ch, uint32_t bps) {
    width = w;
    height = h;
    channels = ch;
    bytes_per_sample = bps;
    data.assign(row_bytes() * h, 0);
  }
  uint8_t* row(uint32_t y) { return data.data() + row_bytes() * y; }
  const uint8_t* row(uint32_t y) const { return data.data() + row_bytes() * y; }
};

// Raw APPn / COM marker as found in a JPEG stream (payload without length).
struct Marker {
  int code = 0;  // 0xE0..0xEF for APPn, 0xFE for COM
  std::vector<uint8_t> payload;
};

struct Metadata {
  std::vector<uint8_t> exif;  // TIFF data (without "Exif\0\0" header)
  std::vector<uint8_t> xmp;   // XMP packet (without namespace header)
  std::vector<uint8_t> icc;   // ICC profile
  std::vector<Marker> other;  // other APPn/COM markers to carry over verbatim
  int orientation = 1;        // EXIF orientation 1..8
};

// Applies an EXIF orientation transform (2..8) to the pixels, returning the
// upright image. Orientation 1 returns a copy.
Image ApplyOrientation(const Image& in, int orientation);

// Converts any Image to 8-bit interleaved RGB (gray replicated).
Image ToRGB8(const Image& in);

}  // namespace dl

#endif  // DLUMINA_SRC_IMAGE_H_
