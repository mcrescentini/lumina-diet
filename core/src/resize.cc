#include "resize.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace dl {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kLobes = 3.0;

double Sinc(double x) {
  if (std::fabs(x) < 1e-8) return 1.0;
  x *= kPi;
  return std::sin(x) / x;
}
double Lanczos(double x) {
  x = std::fabs(x);
  return x < kLobes ? Sinc(x) * Sinc(x / kLobes) : 0.0;
}

struct Contrib {
  int start = 0;
  std::vector<float> w;
};

std::vector<Contrib> BuildContribs(uint32_t in_size, uint32_t out_size) {
  std::vector<Contrib> c(out_size);
  const double scale = double(in_size) / double(out_size);
  const double support = kLobes * std::max(1.0, scale);
  const double filter_scale = std::max(1.0, scale);
  for (uint32_t o = 0; o < out_size; ++o) {
    const double center = (o + 0.5) * scale;
    int lo = int(std::floor(center - support));
    int hi = int(std::ceil(center + support));
    lo = std::max(lo, 0);
    hi = std::min(hi, int(in_size));
    c[o].start = lo;
    double sum = 0;
    for (int i = lo; i < hi; ++i) {
      const double w = Lanczos((i + 0.5 - center) / filter_scale);
      c[o].w.push_back(float(w));
      sum += w;
    }
    if (sum != 0) {
      for (float& w : c[o].w) w = float(w / sum);
    }
  }
  return c;
}

const std::vector<float>& Lut8() {
  static const std::vector<float> lut = [] {
    std::vector<float> l(256);
    for (int i = 0; i < 256; ++i) l[size_t(i)] = SrgbToLinear(i / 255.0f);
    return l;
  }();
  return lut;
}
const std::vector<float>& Lut16() {
  static const std::vector<float> lut = [] {
    std::vector<float> l(65536);
    for (int i = 0; i < 65536; ++i) l[size_t(i)] = SrgbToLinear(i / 65535.0f);
    return l;
  }();
  return lut;
}
// linear (quantized to 1/65535) -> sRGB in [0,1]
const std::vector<float>& LutOut() {
  static const std::vector<float> lut = [] {
    std::vector<float> l(65536);
    for (int i = 0; i < 65536; ++i) l[size_t(i)] = LinearToSrgb(i / 65535.0f);
    return l;
  }();
  return lut;
}

}  // namespace

float SrgbToLinear(float v) {
  return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f);
}
float LinearToSrgb(float v) {
  if (v <= 0.0f) return 0.0f;
  if (v >= 1.0f) return 1.0f;
  return v <= 0.0031308f ? v * 12.92f : 1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f;
}

void ComputeResize(uint32_t w, uint32_t h, ResizeMode mode, uint32_t a, uint32_t b,
                   uint32_t* ow, uint32_t* oh) {
  *ow = w;
  *oh = h;
  double s = 1.0;
  switch (mode) {
    case ResizeMode::kNone:
      return;
    case ResizeMode::kPercent:
      if (a == 0 || a >= 100) return;
      s = a / 100.0;
      break;
    case ResizeMode::kLongEdge: {
      const uint32_t long_edge = std::max(w, h);
      if (a == 0 || long_edge <= a) return;
      s = double(a) / long_edge;
      break;
    }
    case ResizeMode::kBox: {
      if (a == 0 || b == 0) return;
      // Fit inside a x b, allowing the box to be rotated to match orientation.
      const uint32_t bw = (w >= h) == (a >= b) ? a : b;
      const uint32_t bh = (w >= h) == (a >= b) ? b : a;
      s = std::min(double(bw) / w, double(bh) / h);
      if (s >= 1.0) return;
      break;
    }
    case ResizeMode::kMegapixels: {
      const double target = a / 100.0 * 1e6;
      const double px = double(w) * h;
      if (a == 0 || px <= target) return;
      s = std::sqrt(target / px);
      break;
    }
  }
  *ow = std::max<uint32_t>(1, uint32_t(std::lround(w * s)));
  *oh = std::max<uint32_t>(1, uint32_t(std::lround(h * s)));
}

Image Resize(const Image& in, uint32_t ow, uint32_t oh) {
  if (ow == in.width && oh == in.height) return in;
  const uint32_t ch = in.channels;
  const bool wide = in.bytes_per_sample == 2;
  const std::vector<float>& lut = wide ? Lut16() : Lut8();
  const std::vector<float>& lut_out = LutOut();

  // Horizontal pass: in.height x ow (linear float).
  const std::vector<Contrib> hc = BuildContribs(in.width, ow);
  std::vector<float> tmp(size_t(in.height) * ow * ch);
  std::vector<float> lin(size_t(in.width) * ch);
  for (uint32_t y = 0; y < in.height; ++y) {
    const uint8_t* src = in.row(y);
    if (wide) {
      const uint16_t* s16 = reinterpret_cast<const uint16_t*>(src);
      for (size_t i = 0; i < lin.size(); ++i) lin[i] = lut[s16[i]];
    } else {
      for (size_t i = 0; i < lin.size(); ++i) lin[i] = lut[src[i]];
    }
    float* dst = tmp.data() + size_t(y) * ow * ch;
    for (uint32_t x = 0; x < ow; ++x) {
      const Contrib& c = hc[x];
      for (uint32_t k = 0; k < ch; ++k) {
        float acc = 0;
        for (size_t i = 0; i < c.w.size(); ++i) acc += c.w[i] * lin[(size_t(c.start) + i) * ch + k];
        dst[size_t(x) * ch + k] = acc;
      }
    }
  }

  // Vertical pass.
  const std::vector<Contrib> vc = BuildContribs(in.height, oh);
  Image out;
  out.Allocate(ow, oh, ch, in.bytes_per_sample);
  std::vector<float> acc(size_t(ow) * ch);
  for (uint32_t y = 0; y < oh; ++y) {
    std::fill(acc.begin(), acc.end(), 0.0f);
    const Contrib& c = vc[y];
    for (size_t i = 0; i < c.w.size(); ++i) {
      const float w = c.w[i];
      const float* row = tmp.data() + (size_t(c.start) + i) * ow * ch;
      for (size_t j = 0; j < acc.size(); ++j) acc[j] += w * row[j];
    }
    uint8_t* dst = out.row(y);
    for (size_t j = 0; j < acc.size(); ++j) {
      const float l = std::clamp(acc[j], 0.0f, 1.0f);
      const float s = lut_out[size_t(l * 65535.0f + 0.5f)];
      if (wide) {
        reinterpret_cast<uint16_t*>(dst)[j] = uint16_t(s * 65535.0f + 0.5f);
      } else {
        dst[j] = uint8_t(s * 255.0f + 0.5f);
      }
    }
  }
  return out;
}

}  // namespace dl
