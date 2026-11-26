// Diet Lumina — SSIMULACRA 2 perceptual metric.
//
// Port of the SSIMULACRA 2 algorithm by Jon Sneyers (Cloudinary), as published in
// libjxl `tools/ssimulacra2.cc` (BSD-3-Clause, Copyright (c) the JPEG XL Project
// Authors). Recursive Gaussian per Charalampidis [2016], as in libjxl. See
// THIRD_PARTY_NOTICES.md.
#ifndef DLUMINA_SRC_SSIM2_H_
#define DLUMINA_SRC_SSIM2_H_

#include <memory>

#include "image.h"

namespace dl {

// Scores distorted candidates against a reference image. The reference is held by
// pointer and must outlive this object.
class Ssim2Reference {
 public:
  // `ref` may be 8/16-bit, gray or RGB; sRGB transfer is assumed.
  explicit Ssim2Reference(const Image& ref);
  ~Ssim2Reference();
  Ssim2Reference(const Ssim2Reference&) = delete;
  Ssim2Reference& operator=(const Ssim2Reference&) = delete;

  // Score in (-inf, 100]; 100 = identical. `dist` must have the same size.
  double Score(const Image& dist) const;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// Convenience one-shot computation.
double Ssimulacra2(const Image& ref, const Image& dist);

}  // namespace dl

#endif  // DLUMINA_SRC_SSIM2_H_
