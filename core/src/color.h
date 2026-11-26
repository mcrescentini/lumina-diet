// Diet Lumina — color management helpers (Little CMS 2).
#ifndef DLUMINA_SRC_COLOR_H_
#define DLUMINA_SRC_COLOR_H_

#include <cstdint>
#include <string>
#include <vector>

#include "image.h"

namespace dl {

// Builds an RGB ICC profile from CICP/nclx primaries + sRGB-like transfer.
// Supported primaries: 1 (BT.709/sRGB), 9 (BT.2020), 12 (Display P3), 11 (DCI-P3).
// Returns empty on unsupported input.
std::vector<uint8_t> IccFromCicp(int primaries, int transfer);

// True if the profile is absent or describes (approximately) sRGB.
bool IsSrgbLike(const std::vector<uint8_t>& icc);

// Converts the image in place from `icc` to sRGB (perceptual intent, BPC).
// On success `icc` is replaced by an empty vector (sRGB implied). Returns "" on success.
std::string ConvertToSrgb(Image* image, std::vector<uint8_t>* icc);

}  // namespace dl

#endif  // DLUMINA_SRC_COLOR_H_
