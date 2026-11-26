#include "image.h"

#include <cstring>

namespace dl {

Image ApplyOrientation(const Image& in, int orientation) {
  if (orientation < 2 || orientation > 8) return in;
  const bool swap = orientation >= 5;
  Image out;
  out.Allocate(swap ? in.height : in.width, swap ? in.width : in.height, in.channels,
               in.bytes_per_sample);
  const size_t px = size_t(in.channels) * in.bytes_per_sample;
  const uint32_t W = in.width, H = in.height;
  for (uint32_t y = 0; y < H; ++y) {
    const uint8_t* src = in.row(y);
    for (uint32_t x = 0; x < W; ++x) {
      uint32_t ox = 0, oy = 0;
      switch (orientation) {
        case 2: ox = W - 1 - x; oy = y; break;              // mirror horizontal
        case 3: ox = W - 1 - x; oy = H - 1 - y; break;      // rotate 180
        case 4: ox = x; oy = H - 1 - y; break;              // mirror vertical
        case 5: ox = y; oy = x; break;                      // transpose
        case 6: ox = H - 1 - y; oy = x; break;              // rotate 90 CW
        case 7: ox = H - 1 - y; oy = W - 1 - x; break;      // transverse
        case 8: ox = y; oy = W - 1 - x; break;              // rotate 90 CCW
      }
      std::memcpy(out.row(oy) + size_t(ox) * px, src + size_t(x) * px, px);
    }
  }
  return out;
}

Image ToRGB8(const Image& in) {
  if (in.channels == 3 && in.bytes_per_sample == 1) return in;
  Image out;
  out.Allocate(in.width, in.height, 3, 1);
  for (uint32_t y = 0; y < in.height; ++y) {
    const uint8_t* s = in.row(y);
    uint8_t* d = out.row(y);
    for (uint32_t x = 0; x < in.width; ++x) {
      for (uint32_t c = 0; c < 3; ++c) {
        const uint32_t sc = in.channels == 1 ? 0 : c;
        uint8_t v;
        if (in.bytes_per_sample == 1) {
          v = s[size_t(x) * in.channels + sc];
        } else {
          uint16_t w;
          std::memcpy(&w, s + (size_t(x) * in.channels + sc) * 2, 2);
          v = uint8_t((uint32_t(w) * 255 + 32767) / 65535);
        }
        d[size_t(x) * 3 + c] = v;
      }
    }
  }
  return out;
}

}  // namespace dl
