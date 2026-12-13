#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

#include "dlumina/dlumina.h"
#include "exif.h"
#include "image.h"
#include "jpeg_io.h"
#include "resize.h"
#include "ssim2.h"

namespace {

// Synthetic "photo": smooth gradients, edges, texture and mild noise.
dl::Image MakePhoto(uint32_t w, uint32_t h, uint32_t seed = 1) {
  dl::Image img;
  img.Allocate(w, h, 3, 1);
  std::mt19937 rng(seed);
  std::normal_distribution<float> noise(0.0f, 3.0f);
  for (uint32_t y = 0; y < h; ++y) {
    uint8_t* r = img.row(y);
    for (uint32_t x = 0; x < w; ++x) {
      const float fx = float(x) / w, fy = float(y) / h;
      float R = 60 + 150 * fx, G = 80 + 120 * fy, B = 140 - 60 * fx * fy;
      if ((x / 37 + y / 29) % 2 == 0 && fx > 0.5f) { R += 40; G -= 30; }
      const float tex = 20.0f * std::sin(x * 0.35f) * std::cos(y * 0.21f);
      if (fy > 0.6f) { R += tex; G += tex; B += tex; }
      const float d = std::hypot(fx - 0.3f, fy - 0.3f);
      if (d < 0.12f) { R = 230; G = 190; B = 160; }  // skin-like disc
      float px[3] = {R, G, B};
      for (int c = 0; c < 3; ++c) {
        r[x * 3 + c] = uint8_t(std::clamp(px[c] + noise(rng), 0.0f, 255.0f));
      }
    }
  }
  return img;
}

std::vector<uint8_t> HighQualityJpeg(const dl::Image& img, const dl::Metadata* meta = nullptr) {
  dl::EncodeParams p;
  p.distance = 0.3f;  // ~quality 97: a typical "camera / export" file
  p.write_marker = false;
  p.progressive = false;
  std::vector<uint8_t> out;
  EXPECT_EQ(dl::EncodeJpeg(img, meta, p, &out), "");
  return out;
}

struct OptRun {
  int status;
  dl_result r;
  std::vector<uint8_t> out;
};

OptRun Optimize(const std::vector<uint8_t>& in, const dl_options& o) {
  OptRun run;
  std::memset(&run.r, 0, sizeof(run.r));
  run.r.struct_size = sizeof(run.r);
  dl_engine* e = dl_engine_new();
  uint8_t* out = nullptr;
  size_t n = 0;
  run.status = dl_optimize(e, in.data(), in.size(), &o, &out, &n, &run.r, nullptr);
  if (out) {
    run.out.assign(out, out + n);
    dl_free_buffer(out);
  }
  dl_engine_free(e);
  return run;
}

dl_options Defaults() {
  dl_options o;
  dl_options_default(&o);
  return o;
}

}  // namespace

TEST(Ssim2, IdenticalIs100AndDegrades) {
  dl::Image a = MakePhoto(256, 192);
  EXPECT_NEAR(dl::Ssimulacra2(a, a), 100.0, 1e-6);
  dl::EncodeParams p;
  p.write_marker = false;
  std::vector<uint8_t> j1, j2;
  p.distance = 1.0f;
  ASSERT_EQ(dl::EncodeJpeg(a, nullptr, p, &j1), "");
  p.distance = 4.0f;
  ASSERT_EQ(dl::EncodeJpeg(a, nullptr, p, &j2), "");
  dl::Image d1, d2;
  dl::Metadata m;
  dl::JpegInfo ji;
  ASSERT_EQ(dl::DecodeJpeg(j1.data(), j1.size(), true, &d1, &m, &ji), "");
  ASSERT_EQ(dl::DecodeJpeg(j2.data(), j2.size(), true, &d2, &m, &ji), "");
  const double s1 = dl::Ssimulacra2(a, d1), s2 = dl::Ssimulacra2(a, d2);
  EXPECT_GT(s1, s2);
  EXPECT_GT(s1, 70.0);
  EXPECT_LT(s1, 100.0);
}

TEST(Pipeline, OptimizesHighQualityJpeg) {
  auto in = HighQualityJpeg(MakePhoto(1200, 900));
  OptRun r = Optimize(in, Defaults());
  ASSERT_EQ(r.status, DL_OK) << r.r.message;
  EXPECT_LT(r.out.size(), in.size() * 0.8);
  EXPECT_GE(r.r.score, 85.5f - 0.01f);
  EXPECT_EQ(r.r.width, 1200u);
  // Output is a valid JPEG carrying our marker → second pass skips.
  OptRun again = Optimize(r.out, Defaults());
  EXPECT_EQ(again.status, DL_SKIPPED);
  EXPECT_EQ(again.r.skip_reason, DL_SKIP_ALREADY_OPTIMIZED);
}

TEST(Pipeline, LevelsAreOrdered) {
  auto in = HighQualityJpeg(MakePhoto(800, 600, 7));
  dl_options o = Defaults();
  o.min_saving = 0;
  size_t sizes[3];
  for (int lvl = 0; lvl < 3; ++lvl) {
    o.level = lvl;
    OptRun r = Optimize(in, o);
    ASSERT_EQ(r.status, DL_OK) << lvl << " " << r.r.message;
    sizes[lvl] = r.out.size();
  }
  EXPECT_GE(sizes[0], sizes[1]);
  EXPECT_GE(sizes[1], sizes[2]);
}

TEST(Pipeline, KeepsMetadataAndOrientation) {
  dl::Metadata meta;
  // Minimal LE TIFF with Orientation=6.
  meta.exif = {'I', 'I', 42, 0, 8, 0, 0, 0, 1, 0, 0x12, 0x01, 3, 0, 1, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0, 0};
  std::string xmp = "<x:xmpmeta><rdf:Description exif:GPSLatitude=\"1\"/></x:xmpmeta>";
  meta.xmp.assign(xmp.begin(), xmp.end());
  auto in = HighQualityJpeg(MakePhoto(640, 480), &meta);
  OptRun r = Optimize(in, Defaults());
  ASSERT_EQ(r.status, DL_OK) << r.r.message;
  dl::Image img;
  dl::Metadata m;
  dl::JpegInfo ji;
  ASSERT_EQ(dl::DecodeJpeg(r.out.data(), r.out.size(), false, nullptr, &m, &ji), "");
  EXPECT_EQ(m.orientation, 6);
  EXPECT_FALSE(m.xmp.empty());
  EXPECT_TRUE(ji.optimized_marker);

  dl_options o = Defaults();
  o.metadata = DL_META_STRIP_GPS;
  OptRun g = Optimize(in, o);
  ASSERT_EQ(g.status, DL_OK);
  dl::Metadata mg;
  ASSERT_EQ(dl::DecodeJpeg(g.out.data(), g.out.size(), false, nullptr, &mg, &ji), "");
  EXPECT_EQ(std::string(mg.xmp.begin(), mg.xmp.end()).find("GPS"), std::string::npos);

  // Strip all: EXIF gone, so pixels must be rotated (640x480 -> 480x640).
  o.metadata = DL_META_STRIP_ALL;
  OptRun s = Optimize(in, o);
  ASSERT_EQ(s.status, DL_OK);
  EXPECT_EQ(s.r.width, 480u);
  EXPECT_EQ(s.r.height, 640u);
  dl::Metadata ms;
  ASSERT_EQ(dl::DecodeJpeg(s.out.data(), s.out.size(), false, nullptr, &ms, &ji), "");
  EXPECT_TRUE(ms.exif.empty());
  EXPECT_TRUE(ms.xmp.empty());
}

TEST(Pipeline, Resize) {
  auto in = HighQualityJpeg(MakePhoto(1600, 1000));
  dl_options o = Defaults();
  o.resize_mode = DL_RESIZE_LONG_EDGE;
  o.resize_a = 800;
  OptRun r = Optimize(in, o);
  ASSERT_EQ(r.status, DL_OK) << r.r.message;
  EXPECT_EQ(r.r.width, 800u);
  EXPECT_EQ(r.r.height, 500u);
}

TEST(Pipeline, SkipsLowQualityAndGarbage) {
  dl::Image img = MakePhoto(400, 300);
  dl::EncodeParams p;
  p.distance = 6.0f;  // very low quality
  p.write_marker = false;
  std::vector<uint8_t> low;
  ASSERT_EQ(dl::EncodeJpeg(img, nullptr, p, &low), "");
  OptRun r = Optimize(low, Defaults());
  EXPECT_EQ(r.status, DL_SKIPPED);

  std::vector<uint8_t> junk = {0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 1, 2, 3};
  OptRun j = Optimize(junk, Defaults());
  EXPECT_LT(j.status, 0);
  std::vector<uint8_t> txt = {'h', 'e', 'l', 'l', 'o'};
  EXPECT_EQ(Optimize(txt, Defaults()).status, DL_E_FORMAT);
}

TEST(Pipeline, TruncatedJpegDoesNotCrash) {
  auto in = HighQualityJpeg(MakePhoto(500, 400));
  for (size_t cut : {size_t(20), in.size() / 3, in.size() / 2, in.size() - 10}) {
    std::vector<uint8_t> t(in.begin(), in.begin() + long(cut));
    OptRun r = Optimize(t, Defaults());
    (void)r;  // any status is fine; must not crash
  }
}

TEST(Pipeline, HeicToJpeg) {
  const std::string path = std::string(DL_TEST_DATA) + "/sample.heic";
  std::ifstream f(path, std::ios::binary);
  if (!f) GTEST_SKIP() << "no HEIC sample";
  std::vector<uint8_t> in((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  EXPECT_EQ(dl_detect_format(in.data(), in.size()), DL_FORMAT_HEIC);
  OptRun r = Optimize(in, Defaults());
  ASSERT_EQ(r.status, DL_OK) << r.r.message;
  EXPECT_EQ(r.r.input_format, DL_FORMAT_HEIC);
  EXPECT_EQ(dl_detect_format(r.out.data(), r.out.size()), DL_FORMAT_JPEG);
  EXPECT_GT(r.r.width, 0u);
}

TEST(Resize, ComputeModes) {
  uint32_t w, h;
  dl::ComputeResize(4000, 3000, dl::ResizeMode::kPercent, 50, 0, &w, &h);
  EXPECT_EQ(w, 2000u); EXPECT_EQ(h, 1500u);
  dl::ComputeResize(4000, 3000, dl::ResizeMode::kLongEdge, 5000, 0, &w, &h);
  EXPECT_EQ(w, 4000u);  // never upscale
  dl::ComputeResize(3000, 4000, dl::ResizeMode::kBox, 1920, 1080, &w, &h);
  EXPECT_EQ(w, 1080u); EXPECT_EQ(h, 1440u);  // box rotated to portrait (1080x1920)
  dl::ComputeResize(6000, 4000, dl::ResizeMode::kMegapixels, 600, 0, &w, &h);
  EXPECT_NEAR(double(w) * h, 6e6, 2e4);
}

TEST(Image, Orientation) {
  dl::Image a;
  a.Allocate(3, 2, 1, 1);
  for (int i = 0; i < 6; ++i) a.data[size_t(i)] = uint8_t(i);  // [[0 1 2],[3 4 5]]
  dl::Image r = dl::ApplyOrientation(a, 6);  // 90 CW -> [[3 0],[4 1],[5 2]]
  ASSERT_EQ(r.width, 2u);
  ASSERT_EQ(r.height, 3u);
  EXPECT_EQ(r.data, (std::vector<uint8_t>{3, 0, 4, 1, 5, 2}));
}
