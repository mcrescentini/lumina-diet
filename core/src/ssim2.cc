// Port of SSIMULACRA 2 — see ssim2.h for attribution and license.
//
// Memory-efficient implementation: every scale is processed as a stream of rows
// (the recursive Gaussian only needs a small ring of rows), and each XYB channel
// is computed on its own thread. Peak memory is ~8 bytes per pixel (the linear
// pyramid for scales >= 1) instead of ~150 bytes per pixel for a planar version.
#include "ssim2.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <thread>
#include <vector>

#include "resize.h"

namespace dl {
namespace {

constexpr float kC2 = 0.0009f;
constexpr int kNumScales = 6;
constexpr size_t kParallelMinPixels = 1u << 18;

struct Plane3 {
  size_t w = 0, h = 0;
  std::vector<float> p[3];
  void Alloc(size_t W, size_t H) {
    w = W;
    h = H;
    for (auto& v : p) v.assign(W * H, 0.0f);
  }
  float* row(int c, size_t y) { return p[c].data() + y * w; }
  const float* row(int c, size_t y) const { return p[c].data() + y * w; }
};

// ---- Recursive Gaussian (Charalampidis 2016), sigma = 1.5 -----------------
struct RecursiveGaussian {
  float n2[3], d1[3];
  int radius;
};

RecursiveGaussian MakeGaussian(double sigma) {
  RecursiveGaussian rg;
  constexpr double kPi = 3.141592653589793238;
  const double radius = std::round(3.2795 * sigma + 0.2546);
  const double pi_div_2r = kPi / (2.0 * radius);
  const double omega[3] = {pi_div_2r, 3.0 * pi_div_2r, 5.0 * pi_div_2r};
  const double p_1 = +1.0 / std::tan(0.5 * omega[0]);
  const double p_3 = -1.0 / std::tan(0.5 * omega[1]);
  const double p_5 = +1.0 / std::tan(0.5 * omega[2]);
  const double r_1 = +p_1 * p_1 / std::sin(omega[0]);
  const double r_3 = -p_3 * p_3 / std::sin(omega[1]);
  const double r_5 = +p_5 * p_5 / std::sin(omega[2]);
  const double neg_half_sigma2 = -0.5 * sigma * sigma;
  const double recip_radius = 1.0 / radius;
  double rho[3];
  for (int i = 0; i < 3; ++i) rho[i] = std::exp(neg_half_sigma2 * omega[i] * omega[i]) * recip_radius;
  const double D_13 = p_1 * r_3 - r_1 * p_3;
  const double D_35 = p_3 * r_5 - r_3 * p_5;
  const double D_51 = p_5 * r_1 - r_5 * p_1;
  const double zeta_15 = D_35 / D_13;
  const double zeta_35 = D_51 / D_13;
  // Solve A * beta = gamma, A = [[p1 p3 p5],[r1 r3 r5],[z15 z35 1]].
  double A[3][3] = {{p_1, p_3, p_5}, {r_1, r_3, r_5}, {zeta_15, zeta_35, 1.0}};
  const double g[3] = {1.0, radius * radius - sigma * sigma,
                       zeta_15 * rho[0] + zeta_35 * rho[1] + rho[2]};
  const double det = A[0][0] * (A[1][1] * A[2][2] - A[1][2] * A[2][1]) -
                     A[0][1] * (A[1][0] * A[2][2] - A[1][2] * A[2][0]) +
                     A[0][2] * (A[1][0] * A[2][1] - A[1][1] * A[2][0]);
  double inv[3][3];
  inv[0][0] = (A[1][1] * A[2][2] - A[1][2] * A[2][1]) / det;
  inv[0][1] = (A[0][2] * A[2][1] - A[0][1] * A[2][2]) / det;
  inv[0][2] = (A[0][1] * A[1][2] - A[0][2] * A[1][1]) / det;
  inv[1][0] = (A[1][2] * A[2][0] - A[1][0] * A[2][2]) / det;
  inv[1][1] = (A[0][0] * A[2][2] - A[0][2] * A[2][0]) / det;
  inv[1][2] = (A[0][2] * A[1][0] - A[0][0] * A[1][2]) / det;
  inv[2][0] = (A[1][0] * A[2][1] - A[1][1] * A[2][0]) / det;
  inv[2][1] = (A[0][1] * A[2][0] - A[0][0] * A[2][1]) / det;
  inv[2][2] = (A[0][0] * A[1][1] - A[0][1] * A[1][0]) / det;
  double beta[3];
  for (int i = 0; i < 3; ++i) beta[i] = inv[i][0] * g[0] + inv[i][1] * g[1] + inv[i][2] * g[2];
  rg.radius = int(radius);
  for (int i = 0; i < 3; ++i) {
    rg.n2[i] = float(-beta[i] * std::cos(omega[i] * (radius + 1.0)));
    rg.d1[i] = float(-2.0 * std::cos(omega[i]));
  }
  return rg;
}

const RecursiveGaussian& Gauss() {
  static const RecursiveGaussian rg = MakeGaussian(1.5);
  return rg;
}

void Blur1D(const RecursiveGaussian& rg, const float* in, float* out, ptrdiff_t n_total) {
  const ptrdiff_t N = rg.radius;
  float prev[3] = {0, 0, 0}, prev2[3] = {0, 0, 0};
  for (ptrdiff_t n = -N + 1; n < n_total; ++n) {
    const ptrdiff_t left = n - N - 1, right = n + N - 1;
    const float sum = (left >= 0 ? in[left] : 0.0f) + (right < n_total ? in[right] : 0.0f);
    float o = 0;
    for (int k = 0; k < 3; ++k) {
      const float v = rg.n2[k] * sum - rg.d1[k] * prev[k] - prev2[k];
      prev2[k] = prev[k];
      prev[k] = v;
      o += v;
    }
    if (n >= 0) out[n] = o;
  }
}

// Streaming 2D recursive Gaussian: push rows top to bottom, get blurred rows out
// with a lag of radius-1 rows; Flush() emits the remaining rows.
class StreamBlur {
 public:
  StreamBlur(size_t w, size_t h) : w_(w), h_(ptrdiff_t(h)) {
    const RecursiveGaussian& rg = Gauss();
    n_ = rg.radius;
    ring_size_ = size_t(2 * n_ + 2);
    ring_.assign(ring_size_ * w_, 0.0f);
    state_.assign(6 * w_, 0.0f);
    next_ = -n_ + 1;
  }
  // Returns true when `out` received row (pushed_index - radius + 1).
  bool Push(const float* in, float* out) {
    Blur1D(Gauss(), in, ring_.data() + (size_t(rows_in_) % ring_size_) * w_, ptrdiff_t(w_));
    ++rows_in_;
    bool emitted = false;
    while (next_ + n_ - 1 < rows_in_ && next_ < h_) emitted |= Step(out);
    return emitted;
  }
  bool Flush(float* out) {
    if (next_ >= h_) return false;
    while (next_ < h_) {
      if (Step(out)) return true;
    }
    return false;
  }

 private:
  bool Step(float* out) {
    const RecursiveGaussian& rg = Gauss();
    const ptrdiff_t n = next_++;
    const ptrdiff_t top = n - n_ - 1, bottom = n + n_ - 1;
    const float* rt = top >= 0 ? ring_.data() + (size_t(top) % ring_size_) * w_ : nullptr;
    const float* rb =
        (bottom < h_ && bottom < rows_in_) ? ring_.data() + (size_t(bottom) % ring_size_) * w_ : nullptr;
    float* prev[3] = {state_.data(), state_.data() + w_, state_.data() + 2 * w_};
    float* prev2[3] = {state_.data() + 3 * w_, state_.data() + 4 * w_, state_.data() + 5 * w_};
    const bool emit = n >= 0;
    for (size_t x = 0; x < w_; ++x) {
      const float sum = (rt ? rt[x] : 0.0f) + (rb ? rb[x] : 0.0f);
      float acc = 0;
      for (int k = 0; k < 3; ++k) {
        const float v = rg.n2[k] * sum - rg.d1[k] * prev[k][x] - prev2[k][x];
        prev2[k][x] = prev[k][x];
        prev[k][x] = v;
        acc += v;
      }
      if (emit) out[x] = acc;
    }
    return emit;
  }

  size_t w_;
  ptrdiff_t h_;
  ptrdiff_t n_ = 0;
  size_t ring_size_ = 0;
  std::vector<float> ring_, state_;
  ptrdiff_t rows_in_ = 0, next_ = 0;
};

// ---- Linear sources -------------------------------------------------------
const std::vector<float>& LinLut(bool wide) {
  static const std::vector<float> l8 = [] {
    std::vector<float> l(256);
    for (int i = 0; i < 256; ++i) l[size_t(i)] = SrgbToLinear(float(i) / 255.0f);
    return l;
  }();
  static const std::vector<float> l16 = [] {
    std::vector<float> l(65536);
    for (int i = 0; i < 65536; ++i) l[size_t(i)] = SrgbToLinear(float(i) / 65535.0f);
    return l;
  }();
  return wide ? l16 : l8;
}

// Writes linear RGB of row y of an 8/16-bit image into r, g, b.
void ImageLinearRow(const Image& img, size_t y, float* r, float* g, float* b) {
  const std::vector<float>& lut = LinLut(img.bytes_per_sample == 2);
  const uint8_t* s = img.row(uint32_t(y));
  float* dst[3] = {r, g, b};
  for (uint32_t x = 0; x < img.width; ++x) {
    for (int c = 0; c < 3; ++c) {
      const size_t idx = size_t(x) * img.channels + (img.channels == 1 ? 0 : size_t(c));
      uint32_t v;
      if (img.bytes_per_sample == 2) {
        uint16_t w16;
        std::memcpy(&w16, s + idx * 2, 2);
        v = w16;
      } else {
        v = s[idx];
      }
      dst[c][x] = lut[v];
    }
  }
}

// Linear pyramid levels 1..5 (level 0 is read from the image on the fly).
struct Pyramid {
  std::vector<Plane3> levels;  // levels[0] = scale 1
};

void Downsample2Row(const float* a, const float* b, size_t w, float* out) {
  const size_t ow = (w + 1) / 2;
  for (size_t ox = 0; ox < ow; ++ox) {
    const size_t x0 = ox * 2, x1 = std::min(ox * 2 + 1, w - 1);
    out[ox] = 0.25f * (a[x0] + a[x1] + b[x0] + b[x1]);
  }
}

Pyramid BuildPyramid(const Image& img) {
  Pyramid p;
  size_t w = img.width, h = img.height;
  // Level 1 from the image, streaming two rows at a time.
  {
    const size_t ow = (w + 1) / 2, oh = (h + 1) / 2;
    if (ow < 8 || oh < 8) return p;
    Plane3 l1;
    l1.Alloc(ow, oh);
    std::vector<float> ra[3], rb[3];
    for (int c = 0; c < 3; ++c) {
      ra[c].resize(w);
      rb[c].resize(w);
    }
    for (size_t oy = 0; oy < oh; ++oy) {
      ImageLinearRow(img, oy * 2, ra[0].data(), ra[1].data(), ra[2].data());
      ImageLinearRow(img, std::min(oy * 2 + 1, h - 1), rb[0].data(), rb[1].data(), rb[2].data());
      for (int c = 0; c < 3; ++c) Downsample2Row(ra[c].data(), rb[c].data(), w, l1.row(c, oy));
    }
    p.levels.push_back(std::move(l1));
  }
  for (int s = 2; s < kNumScales; ++s) {
    const Plane3& prev = p.levels.back();
    const size_t ow = (prev.w + 1) / 2, oh = (prev.h + 1) / 2;
    if (ow < 8 || oh < 8) break;
    Plane3 n;
    n.Alloc(ow, oh);
    for (int c = 0; c < 3; ++c) {
      for (size_t oy = 0; oy < oh; ++oy) {
        Downsample2Row(prev.row(c, oy * 2), prev.row(c, std::min(oy * 2 + 1, prev.h - 1)), prev.w,
                       n.row(c, oy));
      }
    }
    p.levels.push_back(std::move(n));
  }
  return p;
}

// Linear sRGB -> positive XYB channel `c` for one row.
void XybRow(const float* r, const float* g, const float* b, size_t w, int c, float* out) {
  constexpr float kM02 = 0.078f, kM00 = 0.30f, kM01 = 1.0f - kM02 - kM00;
  constexpr float kM12 = 0.078f, kM10 = 0.23f, kM11 = 1.0f - kM12 - kM10;
  constexpr float kM20 = 0.24342268924547819f, kM21 = 0.20476744424496821f,
                  kM22 = 1.0f - kM20 - kM21;
  constexpr float kBias = 0.0037930732552754493f;
  static const float neg_cbrt_bias = -std::cbrt(kBias);
  for (size_t i = 0; i < w; ++i) {
    const float m0 = std::cbrt(std::max(kM00 * r[i] + kM01 * g[i] + kM02 * b[i] + kBias, 0.0f)) +
                     neg_cbrt_bias;
    const float m1 = std::cbrt(std::max(kM10 * r[i] + kM11 * g[i] + kM12 * b[i] + kBias, 0.0f)) +
                     neg_cbrt_bias;
    const float x = 0.5f * (m0 - m1);
    const float y = 0.5f * (m0 + m1);
    if (c == 0) {
      out[i] = x * 14.f + 0.42f;
    } else if (c == 1) {
      out[i] = y + 0.01f;
    } else {
      const float m2 = std::cbrt(std::max(kM20 * r[i] + kM21 * g[i] + kM22 * b[i] + kBias, 0.0f)) +
                       neg_cbrt_bias;
      out[i] = (m2 - y) + 0.55f;
    }
  }
}

inline double Quartic(double x) {
  x *= x;
  return x * x;
}

struct ScaleScores {
  double avg_ssim[6] = {0};
  double avg_edgediff[12] = {0};
};

// Accumulates SSIM and edge-difference norms for one channel at one scale.
class ChannelScale {
 public:
  ChannelScale(size_t w, size_t h)
      : w_(w), h_(h), b11_(w, h), b22_(w, h), b12_(w, h), bm1_(w, h), bm2_(w, h) {
    ring_ = size_t(2 * Gauss().radius + 2);
    x1_.assign(ring_ * w, 0.0f);
    x2_.assign(ring_ * w, 0.0f);
    tmp_.resize(w);
    for (auto& o : out_) o.resize(w);
  }
  void Push(const float* a, const float* b) {
    std::memcpy(x1_.data() + (in_ % ring_) * w_, a, w_ * sizeof(float));
    std::memcpy(x2_.data() + (in_ % ring_) * w_, b, w_ * sizeof(float));
    ++in_;
    bool e = false;
    for (size_t i = 0; i < w_; ++i) tmp_[i] = a[i] * a[i];
    e = b11_.Push(tmp_.data(), out_[0].data());
    for (size_t i = 0; i < w_; ++i) tmp_[i] = b[i] * b[i];
    b22_.Push(tmp_.data(), out_[1].data());
    for (size_t i = 0; i < w_; ++i) tmp_[i] = a[i] * b[i];
    b12_.Push(tmp_.data(), out_[2].data());
    bm1_.Push(a, out_[3].data());
    bm2_.Push(b, out_[4].data());
    if (e) Consume();
  }
  void Finish(double* ssim2, double* edge4) {
    while (b11_.Flush(out_[0].data())) {
      b22_.Flush(out_[1].data());
      b12_.Flush(out_[2].data());
      bm1_.Flush(out_[3].data());
      bm2_.Flush(out_[4].data());
      Consume();
    }
    const double inv = 1.0 / double(w_ * h_);
    ssim2[0] = inv * ss_[0];
    ssim2[1] = std::sqrt(std::sqrt(inv * ss_[1]));
    edge4[0] = inv * ed_[0];
    edge4[1] = std::sqrt(std::sqrt(inv * ed_[1]));
    edge4[2] = inv * ed_[2];
    edge4[3] = std::sqrt(std::sqrt(inv * ed_[3]));
  }

 private:
  void Consume() {
    const size_t y = out_row_++;
    const float* s11 = out_[0].data();
    const float* s22 = out_[1].data();
    const float* s12 = out_[2].data();
    const float* m1 = out_[3].data();
    const float* m2 = out_[4].data();
    const float* i1 = x1_.data() + (y % ring_) * w_;
    const float* i2 = x2_.data() + (y % ring_) * w_;
    for (size_t x = 0; x < w_; ++x) {
      const float mu1 = m1[x], mu2 = m2[x];
      const float mu11 = mu1 * mu1, mu22 = mu2 * mu2, mu12 = mu1 * mu2;
      const float num_m = 1.0f - (mu1 - mu2) * (mu1 - mu2);
      const float num_s = 2 * (s12[x] - mu12) + kC2;
      const float denom_s = (s11[x] - mu11) + (s22[x] - mu22) + kC2;
      double d = 1.0 - (num_m * num_s / denom_s);
      d = std::max(d, 0.0);
      ss_[0] += d;
      ss_[1] += Quartic(d);
      const double d1 = (1.0 + std::abs(i2[x] - mu2)) / (1.0 + std::abs(i1[x] - mu1)) - 1.0;
      const double artifact = std::max(d1, 0.0);
      ed_[0] += artifact;
      ed_[1] += Quartic(artifact);
      const double detail_lost = std::max(-d1, 0.0);
      ed_[2] += detail_lost;
      ed_[3] += Quartic(detail_lost);
    }
  }

  size_t w_, h_;
  StreamBlur b11_, b22_, b12_, bm1_, bm2_;
  size_t ring_ = 0, in_ = 0, out_row_ = 0;
  std::vector<float> x1_, x2_, tmp_, out_[5];
  double ss_[2] = {0, 0}, ed_[4] = {0, 0, 0, 0};
};

constexpr double kWeight[108] = {
    0.0, 0.0007376606707406586, 0.0, 0.0,
    0.0007793481682867309, 0.0, 0.0, 0.0004371155730107379,
    0.0, 1.1041726426657346, 0.00066284834129271, 0.00015231632783718752,
    0.0, 0.0016406437456599754, 0.0, 1.8422455520539298,
    11.441172603757666, 0.0, 0.0007989109436015163, 0.000176816438078653,
    0.0, 1.8787594979546387, 10.94906990605142, 0.0,
    0.0007289346991508072, 0.9677937080626833, 0.0, 0.00014003424285435884,
    0.9981766977854967, 0.00031949755934435053, 0.0004550992113792063, 0.0,
    0.0, 0.0013648766163243398, 0.0, 0.0,
    0.0, 0.0, 0.0, 7.466890328078848,
    0.0, 17.445833984131262, 0.0006235601634041466, 0.0,
    0.0, 6.683678146179332, 0.00037724407979611296, 1.027889937768264,
    225.20515300849274, 0.0, 0.0, 19.213238186143016,
    0.0011401524586618361, 0.001237755635509985, 176.39317598450694, 0.0,
    0.0, 24.43300999870476, 0.28520802612117757, 0.0004485436923833408,
    0.0, 0.0, 0.0, 34.77906344483772,
    44.835625328877896, 0.0, 0.0, 0.0,
    0.0, 0.0, 0.0, 0.0,
    0.0, 0.0008680556573291698, 0.0, 0.0,
    0.0, 0.0, 0.0, 0.0005313191874358747,
    0.0, 0.00016533814161379112, 0.0, 0.0,
    0.0, 0.0, 0.0, 0.0004179171803251336,
    0.0017290828234722833, 0.0, 0.0020827005846636437, 0.0,
    0.0, 8.826982764996862, 23.19243343998926, 0.0,
    95.1080498811086, 0.9863978034400682, 0.9834382792465353, 0.0012286405048278493,
    171.2667255897307, 0.9807858872435379, 0.0, 0.0,
    0.0, 0.0005130064588990679, 0.0, 0.00010854057858411537,
};

double FinalScore(const std::vector<ScaleScores>& scales) {
  double ssim = 0.0;
  size_t i = 0;
  for (int c = 0; c < 3; ++c) {
    for (size_t scale = 0; scale < scales.size(); ++scale) {
      for (int n = 0; n < 2; ++n) {
        ssim += kWeight[i++] * std::abs(scales[scale].avg_ssim[c * 2 + n]);
        ssim += kWeight[i++] * std::abs(scales[scale].avg_edgediff[c * 4 + n]);
        ssim += kWeight[i++] * std::abs(scales[scale].avg_edgediff[c * 4 + n + 2]);
      }
    }
  }
  ssim = ssim * 0.9562382616834844;
  ssim = 2.326765642916932 * ssim - 0.020884521182843837 * ssim * ssim +
         6.248496625763138e-05 * ssim * ssim * ssim;
  if (ssim > 0) {
    ssim = 100.0 - 10.0 * std::pow(ssim, 0.6276336467831387);
  } else {
    ssim = 100.0;
  }
  return ssim;
}

// Scores one channel over all scales (thread body).
void ScoreChannel(int c, const Image& ref, const Image& dist, const Pyramid& pr, const Pyramid& pd,
                  std::vector<ScaleScores>* scores) {
  const size_t nscales = std::min<size_t>(scores->size(), 1 + pr.levels.size());
  std::vector<float> ra[3], rb[3], xa, xb;
  for (size_t s = 0; s < nscales; ++s) {
    const size_t w = s == 0 ? ref.width : pr.levels[s - 1].w;
    const size_t h = s == 0 ? ref.height : pr.levels[s - 1].h;
    for (int k = 0; k < 3; ++k) {
      ra[k].resize(w);
      rb[k].resize(w);
    }
    xa.resize(w);
    xb.resize(w);
    ChannelScale acc(w, h);
    for (size_t y = 0; y < h; ++y) {
      const float *r1, *g1, *b1, *r2, *g2, *b2;
      if (s == 0) {
        ImageLinearRow(ref, y, ra[0].data(), ra[1].data(), ra[2].data());
        ImageLinearRow(dist, y, rb[0].data(), rb[1].data(), rb[2].data());
        r1 = ra[0].data(); g1 = ra[1].data(); b1 = ra[2].data();
        r2 = rb[0].data(); g2 = rb[1].data(); b2 = rb[2].data();
      } else {
        const Plane3& A = pr.levels[s - 1];
        const Plane3& B = pd.levels[s - 1];
        r1 = A.row(0, y); g1 = A.row(1, y); b1 = A.row(2, y);
        r2 = B.row(0, y); g2 = B.row(1, y); b2 = B.row(2, y);
      }
      XybRow(r1, g1, b1, w, c, xa.data());
      XybRow(r2, g2, b2, w, c, xb.data());
      acc.Push(xa.data(), xb.data());
    }
    acc.Finish(&(*scores)[s].avg_ssim[c * 2], &(*scores)[s].avg_edgediff[c * 4]);
  }
}

double Compute(const Image& ref, const Image& dist) {
  if (ref.width < 8 || ref.height < 8) return 100.0;
  Pyramid pr, pd;
  const bool par = ref.pixel_count() >= kParallelMinPixels;
  if (par) {
    std::thread t([&] { pd = BuildPyramid(dist); });
    pr = BuildPyramid(ref);
    t.join();
  } else {
    pr = BuildPyramid(ref);
    pd = BuildPyramid(dist);
  }
  std::vector<ScaleScores> scores(std::min<size_t>(kNumScales, 1 + pr.levels.size()));
  if (par) {
    std::thread t1([&] { ScoreChannel(1, ref, dist, pr, pd, &scores); });
    std::thread t2([&] { ScoreChannel(2, ref, dist, pr, pd, &scores); });
    ScoreChannel(0, ref, dist, pr, pd, &scores);
    t1.join();
    t2.join();
  } else {
    for (int c = 0; c < 3; ++c) ScoreChannel(c, ref, dist, pr, pd, &scores);
  }
  return FinalScore(scores);
}

}  // namespace

struct Ssim2Reference::Impl {
  const Image* ref = nullptr;
};

Ssim2Reference::Ssim2Reference(const Image& ref) : impl_(new Impl) { impl_->ref = &ref; }

Ssim2Reference::~Ssim2Reference() = default;

double Ssim2Reference::Score(const Image& dist) const {
  const Image& ref = *impl_->ref;
  if (dist.width != ref.width || dist.height != ref.height) return -1000.0;
  return Compute(ref, dist);
}

double Ssimulacra2(const Image& ref, const Image& dist) {
  if (dist.width != ref.width || dist.height != ref.height) return -1000.0;
  return Compute(ref, dist);
}

}  // namespace dl
