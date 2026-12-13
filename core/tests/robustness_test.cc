// Deterministic robustness test: thousands of corrupted inputs must never crash,
// hang or leak (run under -DDL_ASAN=ON in CI).
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

#include "dlumina/dlumina.h"

namespace {

std::vector<uint8_t> Load(const std::string& name) {
  std::ifstream f(std::string(DL_TEST_DATA) + "/" + name, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int OptimizeOnce(dl_engine* e, const std::vector<uint8_t>& in) {
  dl_options o;
  dl_options_default(&o);
  o.force = 1;
  o.skip_low_quality = 0;
  o.min_saving = 0;
  o.max_distance = 1.0f;  // fixed distance: keep the test fast
  o.target_score = 1.0f;
  dl_result r{};
  r.struct_size = sizeof(r);
  uint8_t* out = nullptr;
  size_t n = 0;
  int st = dl_optimize(e, in.data(), in.size(), &o, &out, &n, &r, nullptr);
  if (st == DL_OK) dl_free_buffer(out);
  return st;
}

void Mutate(std::vector<uint8_t>* v, std::mt19937* rng) {
  std::uniform_int_distribution<int> kind(0, 4);
  auto pos = [&] { return std::uniform_int_distribution<size_t>(0, v->size() - 1)(*rng); };
  switch (kind(*rng)) {
    case 0:  // bit flips
      for (int i = 0; i < 8; ++i) (*v)[pos()] ^= uint8_t(1u << ((*rng)() % 8));
      break;
    case 1:  // truncate
      v->resize(std::max<size_t>(1, pos()));
      break;
    case 2:  // overwrite a run with 0xFF / 0x00 (marker confusion)
    {
      size_t p = pos(), len = std::min<size_t>(v->size() - p, 1 + (*rng)() % 64);
      std::fill_n(v->begin() + ptrdiff_t(p), len, ((*rng)() & 1) ? 0xFF : 0x00);
      break;
    }
    case 3:  // random bytes in the header area (sizes, box lengths, DQT)
      for (int i = 0; i < 4; ++i) (*v)[std::min(v->size() - 1, size_t((*rng)() % 600))] = uint8_t((*rng)());
      break;
    default:  // duplicate a chunk
    {
      size_t p = pos(), len = std::min<size_t>(v->size() - p, 1 + (*rng)() % 4096);
      std::vector<uint8_t> chunk(v->begin() + ptrdiff_t(p), v->begin() + ptrdiff_t(p + len));
      v->insert(v->begin() + ptrdiff_t(pos()), chunk.begin(), chunk.end());
    }
  }
}

class Robustness : public ::testing::TestWithParam<const char*> {};

TEST_P(Robustness, CorruptedInputsNeverCrash) {
  const std::vector<uint8_t> base = Load(GetParam());
  ASSERT_FALSE(base.empty());
  dl_engine* e = dl_engine_new();
  std::mt19937 rng(12345);
  const int iterations = std::getenv("DL_ROBUST_ITERS") ? std::atoi(std::getenv("DL_ROBUST_ITERS")) : 300;
  int ok = 0, handled = 0;
  for (int i = 0; i < iterations; ++i) {
    std::vector<uint8_t> v = base;
    const int rounds = 1 + int(rng() % 3);
    for (int k = 0; k < rounds; ++k) Mutate(&v, &rng);
    const int st = OptimizeOnce(e, v);
    EXPECT_NE(st, DL_E_INTERNAL) << "iteration " << i;
    (st == DL_OK ? ok : handled)++;
  }
  dl_engine_free(e);
  RecordProperty("ok", ok);
  RecordProperty("rejected", handled);
}

INSTANTIATE_TEST_SUITE_P(Inputs, Robustness, ::testing::Values("sample.jpg", "sample.heic"));

TEST(Robustness, TinyAndEmptyInputs) {
  dl_engine* e = dl_engine_new();
  for (size_t n = 0; n < 64; ++n) {
    std::vector<uint8_t> v(n, 0xFF);
    if (n > 1) v[1] = 0xD8;
    if (n == 0) v.push_back(0);
    EXPECT_NE(OptimizeOnce(e, v), DL_E_INTERNAL);
  }
  dl_engine_free(e);
}

}  // namespace
