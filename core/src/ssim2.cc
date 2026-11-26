// Port of SSIMULACRA 2 — see ssim2.h for attribution and license.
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
constexpr size_t kParallelMinPixels = 1u << 20;

// Runs fn(i) for i in [0, n) on up to n threads (inline for small work).
template <typename F>
void ParallelFor(int n, size_t work_pixels, F&& fn) {
  if (work_pixels < kParallelMinPixels || n <= 1) {
    for (int i = 0; i < n; ++i) fn(i);
    return;
  }
  std::vector<std::thread> th;
  th.reserve(size_t(n - 1));
  for (int i = 1; i < n; ++i) th.emplace_back([&fn, i] { fn(i); });
  fn(0);
  for (auto& t : th) t.join();
}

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

// 2D blur of one plane (w x h) using scratch buffers.
void BlurPlane(const float* in, float* out, size_t w, size_t h, std::vector<float>& tmp,
               std::vector<float>& state) {
  const RecursiveGaussian& rg = Gauss();
  tmp.resize(w * h);
  for (size_t y = 0; y < h; ++y) Blur1D(rg, in + y * w, tmp.data() + y * w, ptrdiff_t(w));
  // Vertical pass, row-oriented for cache friendliness.
  state.assign(6 * w, 0.0f);
  float* prev[3] = {state.data(), state.data() + w, state.data() + 2 * w};
  float* prev2[3] = {state.data() + 3 * w, state.data() + 4 * w, state.data() + 5 * w};
  const ptrdiff_t N = rg.radius, H = ptrdiff_t(h);
  std::vector<float> sum(w);
  for (ptrdiff_t n = -N + 1; n < H; ++n) {
    const ptrdiff_t top = n - N - 1, bottom = n + N - 1;
    const float* rt = top >= 0 ? tmp.data() + size_t(top) * w : nullptr;
    const float* rb = bottom < H ? tmp.data() + size_t(bottom) * w : nullptr;
    for (size_t x = 0; x < w; ++x) sum[x] = (rt ? rt[x] : 0.0f) + (rb ? rb[x] : 0.0f);
    float* o = n >= 0 ? out + size_t(n) * w : nullptr;
    for (size_t x = 0; x < w; ++x) {
      float acc = 0;
      for (int k = 0; k < 3; ++k) {
        const float v = rg.n2[k] * sum[x] - rg.d1[k] * prev[k][x] - prev2[k][x];
        prev2[k][x] = prev[k][x];
        prev[k][x] = v;
        acc += v;
      }
      if (o) o[x] = acc;
    }
  }
}

void Blur3(const Plane3& in, Plane3* out, std::vector<float>& /*tmp*/, std::vector<float>& /*st*/) {
  out->Alloc(in.w, in.h);
  ParallelFor(3, in.w * in.h, [&](int c) {
    std::vector<float> tmp, st;
    BlurPlane(in.p[c].data(), out->p[c].data(), in.w, in.h, tmp, st);
  });
}

// ---- Color --------------------------------------------------------------
void ToLinear(const Image& img, Plane3* out) {
  out->Alloc(img.width, img.height);
  std::vector<float> lut(img.bytes_per_sample == 2 ? 65536 : 256);
  for (size_t i = 0; i < lut.size(); ++i) lut[i] = SrgbToLinear(float(i) / float(lut.size() - 1));
  for (uint32_t y = 0; y < img.height; ++y) {
    const uint8_t* s = img.row(y);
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
        out->row(c, y)[x] = lut[v];
      }
    }
  }
}

// Linear sRGB -> XYB (opsin), then rescaled to a positive ~0..1 range.
void LinearToPositiveXYB(const Plane3& lin, Plane3* xyb) {
  constexpr float kM02 = 0.078f, kM00 = 0.30f, kM01 = 1.0f - kM02 - kM00;
  constexpr float kM12 = 0.078f, kM10 = 0.23f, kM11 = 1.0f - kM12 - kM10;
  constexpr float kM20 = 0.24342268924547819f, kM21 = 0.20476744424496821f,
                  kM22 = 1.0f - kM20 - kM21;
  constexpr float kBias = 0.0037930732552754493f;
  const float neg_cbrt_bias = -std::cbrt(kBias);
  xyb->Alloc(lin.w, lin.h);
  const size_t n = lin.w * lin.h;
  const float* r = lin.p[0].data();
  const float* g = lin.p[1].data();
  const float* b = lin.p[2].data();
  float* X = xyb->p[0].data();
  float* Y = xyb->p[1].data();
  float* B = xyb->p[2].data();
  const int chunks = n >= kParallelMinPixels ? 4 : 1;
  ParallelFor(chunks, n, [&](int ci) {
  const size_t i0 = n * size_t(ci) / size_t(chunks), i1 = n * size_t(ci + 1) / size_t(chunks);
  for (size_t i = i0; i < i1; ++i) {
    float m0 = kM00 * r[i] + kM01 * g[i] + kM02 * b[i] + kBias;
    float m1 = kM10 * r[i] + kM11 * g[i] + kM12 * b[i] + kBias;
    float m2 = kM20 * r[i] + kM21 * g[i] + kM22 * b[i] + kBias;
    m0 = std::cbrt(std::max(m0, 0.0f)) + neg_cbrt_bias;
    m1 = std::cbrt(std::max(m1, 0.0f)) + neg_cbrt_bias;
    m2 = std::cbrt(std::max(m2, 0.0f)) + neg_cbrt_bias;
    const float x = 0.5f * (m0 - m1);
    const float y = 0.5f * (m0 + m1);
    // MakePositiveXYB
    B[i] = (m2 - y) + 0.55f;
    X[i] = x * 14.f + 0.42f;
    Y[i] = y + 0.01f;
  }
  });
}

void Downsample2(const Plane3& in, Plane3* out) {
  const size_t ow = (in.w + 1) / 2, oh = (in.h + 1) / 2;
  out->Alloc(ow, oh);
  for (int c = 0; c < 3; ++c) {
    for (size_t oy = 0; oy < oh; ++oy) {
      float* ro = out->row(c, oy);
      for (size_t ox = 0; ox < ow; ++ox) {
        float sum = 0;
        for (size_t iy = 0; iy < 2; ++iy) {
          for (size_t ix = 0; ix < 2; ++ix) {
            const size_t x = std::min(ox * 2 + ix, in.w - 1);
            const size_t y = std::min(oy * 2 + iy, in.h - 1);
            sum += in.row(c, y)[x];
          }
        }
        ro[ox] = sum * 0.25f;
      }
    }
  }
}

void Multiply(const Plane3& a, const Plane3& b, Plane3* out) {
  out->Alloc(a.w, a.h);
  for (int c = 0; c < 3; ++c) {
    const size_t n = a.w * a.h;
    for (size_t i = 0; i < n; ++i) out->p[c][i] = a.p[c][i] * b.p[c][i];
  }
}

inline double Quartic(double x) {
  x *= x;
  return x * x;
}

struct ScaleScores {
  double avg_ssim[6];
  double avg_edgediff[12];
};

void SsimMap(const Plane3& m1, const Plane3& m2, const Plane3& s11, const Plane3& s22,
             const Plane3& s12, double* plane_averages) {
  const double one_per_pixels = 1.0 / double(m1.w * m1.h);
  ParallelFor(3, m1.w * m1.h, [&](int c) {
    double sum0 = 0, sum1 = 0;
    const size_t n = m1.w * m1.h;
    for (size_t i = 0; i < n; ++i) {
      const float mu1 = m1.p[c][i], mu2 = m2.p[c][i];
      const float mu11 = mu1 * mu1, mu22 = mu2 * mu2, mu12 = mu1 * mu2;
      const float num_m = 1.0f - (mu1 - mu2) * (mu1 - mu2);
      const float num_s = 2 * (s12.p[c][i] - mu12) + kC2;
      const float denom_s = (s11.p[c][i] - mu11) + (s22.p[c][i] - mu22) + kC2;
      double d = 1.0 - (num_m * num_s / denom_s);
      d = std::max(d, 0.0);
      sum0 += d;
      sum1 += Quartic(d);
    }
    plane_averages[c * 2] = one_per_pixels * sum0;
    plane_averages[c * 2 + 1] = std::sqrt(std::sqrt(one_per_pixels * sum1));
  });
}

void EdgeDiffMap(const Plane3& img1, const Plane3& mu1, const Plane3& img2, const Plane3& mu2,
                 double* plane_averages) {
  const double one_per_pixels = 1.0 / double(img1.w * img1.h);
  ParallelFor(3, img1.w * img1.h, [&](int c) {
    double s[4] = {0, 0, 0, 0};
    const size_t n = img1.w * img1.h;
    for (size_t i = 0; i < n; ++i) {
      const double d1 = (1.0 + std::abs(img2.p[c][i] - mu2.p[c][i])) /
                            (1.0 + std::abs(img1.p[c][i] - mu1.p[c][i])) -
                        1.0;
      const double artifact = std::max(d1, 0.0);
      s[0] += artifact;
      s[1] += Quartic(artifact);
      const double detail_lost = std::max(-d1, 0.0);
      s[2] += detail_lost;
      s[3] += Quartic(detail_lost);
    }
    plane_averages[c * 4] = one_per_pixels * s[0];
    plane_averages[c * 4 + 1] = std::sqrt(std::sqrt(one_per_pixels * s[1]));
    plane_averages[c * 4 + 2] = one_per_pixels * s[2];
    plane_averages[c * 4 + 3] = std::sqrt(std::sqrt(one_per_pixels * s[3]));
  });
}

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

}  // namespace

struct Ssim2Reference::Impl {
  struct Level {
    Plane3 xyb, mu, sigma_sq;
  };
  std::vector<Level> levels;
  uint32_t width = 0, height = 0;
};

Ssim2Reference::Ssim2Reference(const Image& ref) : impl_(new Impl) {
  impl_->width = ref.width;
  impl_->height = ref.height;
  Plane3 lin, next, sq;
  std::vector<float> tmp, st;
  ToLinear(ref, &lin);
  for (int scale = 0; scale < kNumScales; ++scale) {
    if (scale) {
      Downsample2(lin, &next);
      std::swap(lin, next);
    }
    if (lin.w < 8 || lin.h < 8) break;
    Impl::Level L;
    LinearToPositiveXYB(lin, &L.xyb);
    Multiply(L.xyb, L.xyb, &sq);
    Blur3(sq, &L.sigma_sq, tmp, st);
    Blur3(L.xyb, &L.mu, tmp, st);
    impl_->levels.push_back(std::move(L));
  }
}

Ssim2Reference::~Ssim2Reference() = default;

double Ssim2Reference::Score(const Image& dist) const {
  if (dist.width != impl_->width || dist.height != impl_->height) return -1000.0;
  std::vector<ScaleScores> scores;
  Plane3 lin, next, xyb, sq, s22, s12, mu2;
  std::vector<float> tmp, st;
  ToLinear(dist, &lin);
  for (size_t scale = 0; scale < impl_->levels.size(); ++scale) {
    if (scale) {
      Downsample2(lin, &next);
      std::swap(lin, next);
    }
    const Impl::Level& L = impl_->levels[scale];
    LinearToPositiveXYB(lin, &xyb);
    Multiply(xyb, xyb, &sq);
    Blur3(sq, &s22, tmp, st);
    Multiply(L.xyb, xyb, &sq);
    Blur3(sq, &s12, tmp, st);
    Blur3(xyb, &mu2, tmp, st);
    ScaleScores s;
    SsimMap(L.mu, mu2, L.sigma_sq, s22, s12, s.avg_ssim);
    EdgeDiffMap(L.xyb, L.mu, xyb, mu2, s.avg_edgediff);
    scores.push_back(s);
  }
  return FinalScore(scores);
}

double Ssimulacra2(const Image& ref, const Image& dist) {
  Ssim2Reference r(ref);
  return r.Score(dist);
}

}  // namespace dl
