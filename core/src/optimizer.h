// Diet Lumina — optimization pipeline and perceptual quality search.
#ifndef DLUMINA_SRC_OPTIMIZER_H_
#define DLUMINA_SRC_OPTIMIZER_H_

#include <cstdint>
#include <vector>

#include "dlumina/dlumina.h"
#include "image.h"

namespace dl {

struct LevelParams {
  float target;        // SSIMULACRA2 target
  float max_distance;  // jpegli distance cap (local quality guarantee)
  float min_distance;
  bool subsample_420;
  bool adaptive_quant;
};

LevelParams ParamsForLevel(int level);

// Builds a mosaic of representative 256x256 tiles (aligned to 16 px) when the image
// is larger than ~3 MP; otherwise returns the image itself.
Image BuildMosaic(const Image& img);

int Optimize(const uint8_t* in, size_t in_len, const dl_options& opts,
             std::vector<uint8_t>* out, dl_result* res, volatile int32_t* cancel);

// Decodes a JPEG/HEIC into pixels (no processing). Returns "" on success.
std::string DecodeAny(const uint8_t* data, size_t len, Image* img);

}  // namespace dl

#endif  // DLUMINA_SRC_OPTIMIZER_H_
