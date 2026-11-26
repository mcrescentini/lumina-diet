// Diet Lumina — high quality downscaling (Lanczos-3 in linear light).
#ifndef DLUMINA_SRC_RESIZE_H_
#define DLUMINA_SRC_RESIZE_H_

#include <cstdint>

#include "image.h"

namespace dl {

enum class ResizeMode { kNone = 0, kPercent = 1, kLongEdge = 2, kBox = 3, kMegapixels = 4 };

// Computes the target size. Never upscales; returns the input size when no
// resize is needed. For kMegapixels, `a` is megapixels * 100.
void ComputeResize(uint32_t w, uint32_t h, ResizeMode mode, uint32_t a, uint32_t b,
                   uint32_t* ow, uint32_t* oh);

// Resizes with a Lanczos-3 filter in linear light (sRGB transfer assumed).
Image Resize(const Image& in, uint32_t ow, uint32_t oh);

// sRGB <-> linear helpers (shared with the metric).
float SrgbToLinear(float v);
float LinearToSrgb(float v);

}  // namespace dl

#endif  // DLUMINA_SRC_RESIZE_H_
