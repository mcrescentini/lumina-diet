// libFuzzer target: feeds arbitrary bytes to the public API.
// Build (Linux/clang): cmake -DDL_FUZZ=ON -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
// Run:   ./build-fuzz/core/fuzz_optimize -max_len=2000000 -timeout=30 core/tests/data
#include <cstddef>
#include <cstdint>

#include "dlumina/dlumina.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  static dl_engine* eng = dl_engine_new();
  dl_options o;
  dl_options_default(&o);
  // Keep iterations cheap: fixed distance, no search.
  o.max_distance = 1.0f;
  o.target_score = 1.0f;
  o.min_saving = 0.0f;
  o.force = 1;
  o.allow_secondary = 1;
  o.skip_low_quality = 0;
  dl_result r{};
  r.struct_size = sizeof(r);
  uint8_t* out = nullptr;
  size_t out_len = 0;
  if (dl_optimize(eng, data, size, &o, &out, &out_len, &r, nullptr) == DL_OK) dl_free_buffer(out);
  double s;
  dl_compare(data, size, data, size, &s);
  dl_detect_format(data, size);
  return 0;
}
