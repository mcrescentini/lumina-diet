// Diet Lumina — JPEG decode (libjpeg-turbo) and encode (jpegli).
#ifndef DLUMINA_SRC_JPEG_IO_H_
#define DLUMINA_SRC_JPEG_IO_H_

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "image.h"

namespace dl {

struct JpegInfo {
  uint32_t width = 0, height = 0;
  bool progressive = false;
  bool cmyk = false;
  bool has_secondary_images = false;  // MPF marker or data after EOI (HDR gain maps, depth)
  bool optimized_marker = false;      // already processed by Diet Lumina
  int estimated_quality = -1;         // IJG-equivalent quality 1..100 (-1 unknown)
  int chroma_h = 1, chroma_v = 1;     // luma sampling factors (2,2 = 4:2:0)
};

// Decodes a JPEG. `want_pixels` = false parses headers/markers only.
// Returns an empty string on success, else an error message.
std::string DecodeJpeg(const uint8_t* data, size_t size, bool want_pixels, Image* image,
                       Metadata* meta, JpegInfo* info);

struct EncodeParams {
  float distance = 1.0f;     // butteraugli distance (jpegli)
  bool progressive = true;
  bool subsample_420 = false;
  bool adaptive_quant = true;  // jpegli adaptive quantization
  bool write_marker = true;  // Diet Lumina COM marker
  std::string marker_text;
};

// Encodes `image` (8/16-bit, gray or RGB) with metadata. Returns "" on success.
std::string EncodeJpeg(const Image& image, const Metadata* meta, const EncodeParams& p,
                       std::vector<uint8_t>* out);

// The COM marker prefix written into every output file.
extern const char kMarkerPrefix[];

}  // namespace dl

#endif  // DLUMINA_SRC_JPEG_IO_H_
