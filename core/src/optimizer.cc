#include "optimizer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "color.h"
#include "exif.h"
#include "heif_io.h"
#include "jpeg_io.h"
#include "resize.h"
#include "ssim2.h"

namespace dl {
namespace {

constexpr uint64_t kMaxPixels = 500ull * 1000 * 1000;
constexpr uint32_t kMaxSide = 65000;
constexpr uint32_t kMinSide = 16;
constexpr int kLowQualityThreshold = 65;
constexpr size_t kMosaicThreshold = 3u * 1000 * 1000;
constexpr uint32_t kTile = 512;
constexpr uint32_t kMosaicCols = 4;
constexpr size_t kMosaicTiles = 12;
constexpr float kMosaicMargin = 1.0f;

using Clock = std::chrono::steady_clock;
double Ms(Clock::time_point a, Clock::time_point b) {
  return std::chrono::duration<double, std::milli>(b - a).count();
}

void SetMsg(dl_result* r, const std::string& m) {
  std::snprintf(r->message, sizeof(r->message), "%s", m.c_str());
}

bool Cancelled(volatile int32_t* c) { return c && *c != 0; }

int Fail(dl_result* r, int status, const std::string& msg) {
  r->status = status;
  SetMsg(r, msg);
  return status;
}
int Skip(dl_result* r, int reason, const std::string& msg) {
  r->status = DL_SKIPPED;
  r->skip_reason = reason;
  SetMsg(r, msg);
  return DL_SKIPPED;
}

// Mean absolute luma gradient of a tile (8-bit or 16-bit).
double TileDetail(const Image& img, uint32_t x0, uint32_t y0) {
  double acc = 0;
  size_t n = 0;
  auto luma = [&](uint32_t x, uint32_t y) -> double {
    const uint8_t* r = img.row(y);
    const size_t i = size_t(x) * img.channels;
    if (img.bytes_per_sample == 1) {
      if (img.channels == 1) return r[i];
      return 0.299 * r[i] + 0.587 * r[i + 1] + 0.114 * r[i + 2];
    }
    const uint16_t* r16 = reinterpret_cast<const uint16_t*>(r);
    if (img.channels == 1) return r16[i] / 257.0;
    return (0.299 * r16[i] + 0.587 * r16[i + 1] + 0.114 * r16[i + 2]) / 257.0;
  };
  for (uint32_t y = y0; y + 2 < y0 + kTile; y += 2) {
    for (uint32_t x = x0; x + 2 < x0 + kTile; x += 2) {
      const double c = luma(x, y);
      acc += std::fabs(c - luma(x + 2, y)) + std::fabs(c - luma(x, y + 2));
      ++n;
    }
  }
  return n ? acc / double(n) : 0.0;
}

std::string ProgressiveLabel(bool p) { return p ? "progressive" : "baseline"; }

}  // namespace

LevelParams ParamsForLevel(int level) {
  switch (level) {
    // SSIMULACRA2 targets vs the decoded input. Recompressing an existing JPEG always
    // adds some requantization error, so ~90 is out of reach for noisy photos; these
    // values were calibrated on camera JPEGs (see roadmaps/BENCHMARK.md).
    case DL_LEVEL_MAX: return {88.5f, 1.4f, 0.25f, false, false};
    case DL_LEVEL_MEDIUM: return {81.0f, 3.0f, 0.4f, false, true};
    case DL_LEVEL_HIGH:
    default: return {85.5f, 2.2f, 0.3f, false, true};
  }
}

Image BuildMosaic(const Image& img) {
  if (img.pixel_count() <= kMosaicThreshold || img.width < kTile || img.height < kTile) {
    return img;
  }
  struct T {
    uint32_t x, y;
    double detail;
  };
  std::vector<T> tiles;
  // Non-overlapping grid; origins are multiples of 256 (hence of 16).
  for (uint32_t y = 0; y + kTile <= img.height; y += kTile) {
    for (uint32_t x = 0; x + kTile <= img.width; x += kTile) {
      tiles.push_back({x, y, TileDetail(img, x, y)});
    }
  }
  std::sort(tiles.begin(), tiles.end(), [](const T& a, const T& b) {
    return a.detail < b.detail;
  });
  const size_t k = std::min(kMosaicTiles, tiles.size());
  std::vector<T> pick;
  for (size_t i = 0; i < k; ++i) {
    pick.push_back(tiles[size_t((i + 0.5) * double(tiles.size()) / double(k))]);
  }
  const uint32_t cols = std::min<uint32_t>(kMosaicCols, uint32_t(k));
  const uint32_t rows = uint32_t((k + cols - 1) / cols);
  Image m;
  m.Allocate(cols * kTile, rows * kTile, img.channels, img.bytes_per_sample);
  const size_t px = size_t(img.channels) * img.bytes_per_sample;
  for (size_t i = 0; i < pick.size(); ++i) {
    const uint32_t mx = uint32_t(i % cols) * kTile, my = uint32_t(i / cols) * kTile;
    for (uint32_t r = 0; r < kTile; ++r) {
      std::memcpy(m.row(my + r) + size_t(mx) * px, img.row(pick[i].y + r) + size_t(pick[i].x) * px,
                  size_t(kTile) * px);
    }
  }
  // Fill unused cells (last row) by repeating the first tiles, so no flat areas bias scores.
  for (size_t i = pick.size(); i < size_t(cols) * rows; ++i) {
    const size_t src = i % pick.size();
    const uint32_t mx = uint32_t(i % cols) * kTile, my = uint32_t(i / cols) * kTile;
    const uint32_t sx = uint32_t(src % cols) * kTile, sy = uint32_t(src / cols) * kTile;
    for (uint32_t r = 0; r < kTile; ++r) {
      std::memcpy(m.row(my + r) + size_t(mx) * px, m.row(sy + r) + size_t(sx) * px,
                  size_t(kTile) * px);
    }
  }
  return m;
}

std::string DecodeAny(const uint8_t* data, size_t len, Image* img) {
  Metadata meta;
  if (len >= 2 && data[0] == 0xFF && data[1] == 0xD8) {
    JpegInfo info;
    std::string e = DecodeJpeg(data, len, true, img, &meta, &info);
    if (e.empty() && info.cmyk) return "CMYK JPEG not supported";
    return e;
  }
  if (IsHeif(data, len)) {
    HeifInfo info;
    return DecodeHeif(data, len, img, &meta, &info);
  }
  return "unsupported format";
}

int Optimize(const uint8_t* in, size_t in_len, const dl_options& o, std::vector<uint8_t>* out,
             dl_result* res, volatile int32_t* cancel) {
  const auto t0 = Clock::now();
  res->in_bytes = in_len;
  res->estimated_input_quality = -1;

  const bool is_jpeg = in_len >= 2 && in[0] == 0xFF && in[1] == 0xD8;
  const bool is_heif = !is_jpeg && IsHeif(in, in_len);
  if (!is_jpeg && !is_heif) return Fail(res, DL_E_FORMAT, "unsupported format");
  res->input_format = is_jpeg ? DL_FORMAT_JPEG : DL_FORMAT_HEIC;

  Image img;
  Metadata meta;
  bool src_progressive = true;

  // ---- Decode ---------------------------------------------------------------
  if (is_jpeg) {
    JpegInfo info;
    Metadata probe;
    std::string e = DecodeJpeg(in, in_len, false, nullptr, &probe, &info);
    if (!e.empty()) return Fail(res, DL_E_CORRUPT, e);
    res->estimated_input_quality = info.estimated_quality;
    if (info.optimized_marker && !o.force) {
      return Skip(res, DL_SKIP_ALREADY_OPTIMIZED, "already optimized by Diet Lumina");
    }
    if (info.cmyk) return Skip(res, DL_SKIP_CMYK, "CMYK JPEG not supported");
    if (info.has_secondary_images && !o.allow_secondary) {
      return Skip(res, DL_SKIP_SECONDARY_IMAGES,
                  "contains secondary images (HDR gain map / depth): kept intact");
    }
    if (info.width > kMaxSide || info.height > kMaxSide ||
        uint64_t(info.width) * info.height > kMaxPixels) {
      return Fail(res, DL_E_TOO_LARGE, "image too large");
    }
    if (info.width < kMinSide || info.height < kMinSide) {
      return Skip(res, DL_SKIP_TOO_SMALL, "image too small");
    }
    const bool resizing = o.resize_mode != DL_RESIZE_NONE;
    if (o.skip_low_quality && !resizing && info.estimated_quality > 0 &&
        info.estimated_quality < kLowQualityThreshold) {
      return Skip(res, DL_SKIP_LOW_QUALITY,
                  "already heavily compressed (quality ~" +
                      std::to_string(info.estimated_quality) + ")");
    }
    if (Cancelled(cancel)) return Fail(res, DL_E_CANCELLED, "cancelled");
    e = DecodeJpeg(in, in_len, true, &img, &meta, &info);
    if (!e.empty()) return Fail(res, DL_E_CORRUPT, e);
    src_progressive = info.progressive;
  } else {
    HeifInfo info;
    std::string e = DecodeHeif(in, in_len, &img, &meta, &info);
    if (!e.empty()) return Fail(res, DL_E_CORRUPT, e);
    if (info.hdr) return Fail(res, DL_E_UNSUPPORTED, "HDR (PQ/HLG) HEIC not supported yet");
    if (uint64_t(img.width) * img.height > kMaxPixels) {
      return Fail(res, DL_E_TOO_LARGE, "image too large");
    }
  }
  const auto t1 = Clock::now();
  res->ms_decode = Ms(t0, t1);
  if (Cancelled(cancel)) return Fail(res, DL_E_CANCELLED, "cancelled");

  // ---- Process: orientation, color, resize, metadata --------------------------
  int orientation = meta.orientation;
  if (o.metadata == DL_META_STRIP_ALL && orientation != 1) {
    img = ApplyOrientation(img, orientation);  // no EXIF left to rotate it at view time
    orientation = 1;
  }
  const bool to_srgb = o.color == DL_COLOR_SRGB || (o.color == DL_COLOR_AUTO && is_heif);
  if (to_srgb && !IsSrgbLike(meta.icc)) {
    std::string e = ConvertToSrgb(&img, &meta.icc);
    if (!e.empty()) return Fail(res, DL_E_CORRUPT, e);
  } else if (to_srgb) {
    meta.icc.clear();  // sRGB implied
  }
  bool resized = false;
  if (o.resize_mode != DL_RESIZE_NONE) {
    uint32_t a = o.resize_a, b = o.resize_b;
    if (o.resize_mode == DL_RESIZE_BOX && orientation >= 5) std::swap(a, b);
    uint32_t ow, oh;
    ComputeResize(img.width, img.height, static_cast<ResizeMode>(o.resize_mode), a, b, &ow, &oh);
    if (ow != img.width || oh != img.height) {
      img = Resize(img, ow, oh);
      resized = true;
    }
  }
  bool meta_changed = false;
  if (o.metadata == DL_META_STRIP_ALL) {
    meta_changed = !meta.exif.empty() || !meta.xmp.empty() || !meta.other.empty();
    meta.exif.clear();
    meta.xmp.clear();
    meta.other.clear();
  } else if (o.metadata == DL_META_STRIP_GPS) {
    if (ExifStripGps(meta.exif)) meta_changed = true;
    if (XmpStripGps(meta.xmp)) meta_changed = true;
  }
  if (Cancelled(cancel)) return Fail(res, DL_E_CANCELLED, "cancelled");

  // ---- Search ---------------------------------------------------------------
  LevelParams lp = ParamsForLevel(o.level);
  if (o.target_score > 0) lp.target = o.target_score;
  if (o.max_distance > 0) lp.max_distance = o.max_distance;

  EncodeParams ep;
  ep.progressive = false;
  ep.subsample_420 = lp.subsample_420;
  ep.adaptive_quant = lp.adaptive_quant;
  ep.write_marker = false;
  uint32_t iters = 0;
  std::string err;

  // Scores the image `probe` encoded at distance d against `ref`.
  auto score_at = [&](const Image& probe, const Ssim2Reference& ref, float d, double* s) -> bool {
    ++iters;
    ep.distance = d;
    std::vector<uint8_t> buf;
    err = EncodeJpeg(probe, nullptr, ep, &buf);
    if (!err.empty()) return false;
    Image dec;
    Metadata m;
    JpegInfo ji;
    err = DecodeJpeg(buf.data(), buf.size(), true, &dec, &m, &ji);
    if (!err.empty()) return false;
    *s = ref.Score(dec);
    return true;
  };

  struct Found {
    bool ok = false;      // no internal error
    bool reached = false; // a distance meeting the target exists
    float d = 0;
    double s = 0;
  };
  // Largest distance in [lo, hi] whose score is >= target (bisection, monotonic assumption).
  auto search = [&](const Image& probe, const Ssim2Reference& ref, float target, float lo,
                    float hi, int max_steps) -> Found {
    Found f;
    double s = 0;
    if (!score_at(probe, ref, hi, &s)) return f;
    f.ok = true;
    if (s >= target) {
      f.reached = true;
      f.d = hi;
      f.s = s;
      return f;
    }
    if (!score_at(probe, ref, lo, &s)) {
      f.ok = false;
      return f;
    }
    f.d = lo;
    f.s = s;
    if (s < target) return f;
    f.reached = true;
    for (int i = 0; i < max_steps && hi - lo > 0.05f; ++i) {
      if (Cancelled(cancel)) break;
      const float mid = 0.5f * (lo + hi);
      if (!score_at(probe, ref, mid, &s)) {
        f.ok = false;
        return f;
      }
      if (s >= target) {
        lo = mid;
        f.d = mid;
        f.s = s;
      } else {
        hi = mid;
      }
    }
    return f;
  };

  Found found;
  const bool use_mosaic = !o.full_metric && img.pixel_count() > kMosaicThreshold;
  if (!use_mosaic) {
    const Ssim2Reference ref(img);
    found = search(img, ref, lp.target, lp.min_distance, lp.max_distance, 7);
  } else {
    // 1) Fast search on a mosaic of representative tiles (slightly stricter target).
    const Image mosaic = BuildMosaic(img);
    Found fm;
    {
      const Ssim2Reference mref(mosaic);
      fm = search(mosaic, mref, lp.target + kMosaicMargin, lp.min_distance, lp.max_distance, 6);
    }
    if (Cancelled(cancel)) return Fail(res, DL_E_CANCELLED, "cancelled");
    if (!fm.ok) return Fail(res, DL_E_INTERNAL, err);
    found = fm;
    if (fm.reached) {
      // 2) Verify on the full image; refine downwards if large-scale errors show up.
      const Ssim2Reference fref(img);
      double sf = 0;
      if (!score_at(img, fref, fm.d, &sf)) return Fail(res, DL_E_INTERNAL, err);
      found.s = sf;
      if (sf < lp.target) {
        // Secant-style refinement on the full image (max 5 evaluations), modelling
        // the score deficit as proportional to the distance.
        found.reached = false;
        float d_fail = fm.d;
        double s_fail = sf;
        float d = std::max(lp.min_distance,
                           fm.d * float((100.0 - lp.target) / std::max(1e-3, 100.0 - sf)));
        for (int step = 0; step < 4; ++step) {
          if (Cancelled(cancel)) break;
          double s = 0;
          if (!score_at(img, fref, d, &s)) return Fail(res, DL_E_INTERNAL, err);
          if (s >= lp.target) {
            found.reached = true;
            found.d = d;
            found.s = s;
            // Try to move up towards the failing point (aim slightly above target).
            const double aim = lp.target + 0.3;
            if (s <= aim || s == s_fail) break;
            const float up = d + (d_fail - d) * float((s - aim) / (s - s_fail));
            if (up - d < 0.03f) break;
            d = up;
          } else {
            if (found.reached) break;  // previous step passed: keep it
            d_fail = d;
            s_fail = s;
            if (d <= lp.min_distance) break;
            const float ratio = float((100.0 - lp.target) / std::max(1e-3, 100.0 - s));
            d = std::max(lp.min_distance, d * ratio * ratio - 0.03f);
          }
        }
        if (!found.reached && d_fail > lp.min_distance && !Cancelled(cancel)) {
          double s = 0;
          if (!score_at(img, fref, lp.min_distance, &s)) return Fail(res, DL_E_INTERNAL, err);
          if (s >= lp.target) {
            found.reached = true;
            found.d = lp.min_distance;
            found.s = s;
          }
        }
      }
    }
  }
  if (Cancelled(cancel)) return Fail(res, DL_E_CANCELLED, "cancelled");
  if (!found.ok) return Fail(res, DL_E_INTERNAL, err);
  const bool reached = found.reached;
  const float best_d = found.d;
  const double best_s = found.s;
  const auto t2 = Clock::now();
  res->ms_search = Ms(t1, t2);
  res->iterations = iters;

  const bool must_output = is_heif || resized || meta_changed;
  if (!reached && !must_output) {
    return Skip(res, DL_SKIP_TARGET_UNREACHABLE,
                "quality target not reachable without growing the file");
  }

  // ---- Final encode ----------------------------------------------------------
  if (orientation != meta.orientation && !meta.exif.empty()) {
    ExifSetOrientation(meta.exif, orientation);
  }
  ep.distance = best_d;
  ep.progressive = o.progressive == DL_PROG_ALWAYS ||
                   (o.progressive == DL_PROG_KEEP && (is_heif || src_progressive));
  ep.write_marker = true;
  char marker[96];
  std::snprintf(marker, sizeof(marker), "%sv%s level=%d d=%.2f", kMarkerPrefix, DL_ENGINE_VERSION,
                o.level, best_d);
  ep.marker_text = marker;
  err = EncodeJpeg(img, &meta, ep, out);
  if (!err.empty()) return Fail(res, DL_E_INTERNAL, err);
  const auto t3 = Clock::now();
  res->ms_encode = Ms(t2, t3);
  res->ms_total = Ms(t0, t3);
  res->distance = best_d;
  res->score = float(best_s);
  res->width = img.width;
  res->height = img.height;
  res->out_bytes = out->size();

  if (is_jpeg && !must_output) {
    const double limit = double(in_len) * (1.0 - double(o.min_saving));
    if (double(out->size()) > limit) {
      out->clear();
      res->out_bytes = 0;
      return Skip(res, DL_SKIP_NO_GAIN, "saving below threshold");
    }
  }
  res->status = DL_OK;
  SetMsg(res, ProgressiveLabel(ep.progressive));
  return DL_OK;
}

}  // namespace dl
