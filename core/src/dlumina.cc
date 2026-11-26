#include "dlumina/dlumina.h"

#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

#include "heif_io.h"
#include "optimizer.h"
#include "ssim2.h"

struct dl_engine {
  int reserved = 0;
};

extern "C" {

const char* dl_version(void) { return DL_ENGINE_VERSION; }

void dl_options_default(dl_options* o) {
  if (!o) return;
  std::memset(o, 0, sizeof(*o));
  o->struct_size = sizeof(dl_options);
  o->level = DL_LEVEL_HIGH;
  o->progressive = DL_PROG_KEEP;
  o->metadata = DL_META_KEEP;
  o->resize_mode = DL_RESIZE_NONE;
  o->color = DL_COLOR_AUTO;
  o->skip_low_quality = 1;
  o->min_saving = 0.05f;
}

dl_engine* dl_engine_new(void) {
  try {
    return new dl_engine();
  } catch (...) {
    return nullptr;
  }
}

void dl_engine_free(dl_engine* engine) { delete engine; }

int dl_optimize(dl_engine* engine, const uint8_t* in, size_t in_len, const dl_options* opts,
                uint8_t** out, size_t* out_len, dl_result* result, volatile int32_t* cancel) {
  if (!result || result->struct_size != sizeof(dl_result)) return DL_E_ARGS;
  const uint32_t rs = result->struct_size;
  std::memset(result, 0, sizeof(*result));
  result->struct_size = rs;
  if (!engine || !in || !opts || !out || !out_len || opts->struct_size != sizeof(dl_options)) {
    result->status = DL_E_ARGS;
    return DL_E_ARGS;
  }
  *out = nullptr;
  *out_len = 0;
  try {
    std::vector<uint8_t> buf;
    const int st = dl::Optimize(in, in_len, *opts, &buf, result, cancel);
    if (st == DL_OK) {
      uint8_t* p = static_cast<uint8_t*>(std::malloc(buf.size()));
      if (!p) {
        result->status = DL_E_INTERNAL;
        return DL_E_INTERNAL;
      }
      std::memcpy(p, buf.data(), buf.size());
      *out = p;
      *out_len = buf.size();
    }
    return st;
  } catch (const std::bad_alloc&) {
    result->status = DL_E_TOO_LARGE;
    std::strncpy(result->message, "out of memory", sizeof(result->message) - 1);
    return DL_E_TOO_LARGE;
  } catch (...) {
    result->status = DL_E_INTERNAL;
    std::strncpy(result->message, "internal error", sizeof(result->message) - 1);
    return DL_E_INTERNAL;
  }
}

void dl_free_buffer(uint8_t* buf) { std::free(buf); }

int dl_compare(const uint8_t* a, size_t a_len, const uint8_t* b, size_t b_len, double* score) {
  if (!a || !b || !score) return DL_E_ARGS;
  try {
    dl::Image ia, ib;
    if (!dl::DecodeAny(a, a_len, &ia).empty()) return DL_E_CORRUPT;
    if (!dl::DecodeAny(b, b_len, &ib).empty()) return DL_E_CORRUPT;
    if (ia.width != ib.width || ia.height != ib.height) return DL_E_ARGS;
    *score = dl::Ssimulacra2(ia, ib);
    return DL_OK;
  } catch (...) {
    return DL_E_INTERNAL;
  }
}

int dl_compare_rgb8(uint32_t w, uint32_t h, const uint8_t* a, const uint8_t* b, double* score) {
  if (!a || !b || !score || w == 0 || h == 0) return DL_E_ARGS;
  try {
    dl::Image ia, ib;
    ia.Allocate(w, h, 3, 1);
    ib.Allocate(w, h, 3, 1);
    std::memcpy(ia.data.data(), a, ia.data.size());
    std::memcpy(ib.data.data(), b, ib.data.size());
    *score = dl::Ssimulacra2(ia, ib);
    return DL_OK;
  } catch (...) {
    return DL_E_INTERNAL;
  }
}

int dl_detect_format(const uint8_t* d, size_t n) {
  if (!d) return DL_FORMAT_UNKNOWN;
  if (n >= 3 && d[0] == 0xFF && d[1] == 0xD8 && d[2] == 0xFF) return DL_FORMAT_JPEG;
  if (dl::IsHeif(d, n)) return DL_FORMAT_HEIC;
  return DL_FORMAT_UNKNOWN;
}

}  // extern "C"
