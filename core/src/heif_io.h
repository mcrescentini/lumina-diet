// Diet Lumina — HEIC/HEIF decoding through libheif.
#ifndef DLUMINA_SRC_HEIF_IO_H_
#define DLUMINA_SRC_HEIF_IO_H_

#include <cstddef>
#include <cstdint>
#include <string>

#include "image.h"

namespace dl {

struct HeifInfo {
  int bit_depth = 8;
  bool hdr = false;           // PQ/HLG transfer: not supported in v1
  int extra_images = 0;       // number of top-level images besides the primary
};

// True if the buffer looks like an ISO-BMFF HEIF/HEIC/AVIF file.
bool IsHeif(const uint8_t* data, size_t size);

// Decodes the primary image (transformations applied: output is upright, so the
// returned EXIF orientation is reset to 1). Returns "" on success.
std::string DecodeHeif(const uint8_t* data, size_t size, Image* image, Metadata* meta,
                       HeifInfo* info);

}  // namespace dl

#endif  // DLUMINA_SRC_HEIF_IO_H_
