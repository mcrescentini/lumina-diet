/* Diet Lumina core engine — public C API (v1).
 * Stable ABI boundary between the C++ engine and the Go application.
 * All functions are thread-safe as long as each thread uses its own dl_engine. */
#ifndef DLUMINA_DLUMINA_H_
#define DLUMINA_DLUMINA_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
#define DL_API
#else
#define DL_API __attribute__((visibility("default")))
#endif

typedef struct dl_engine dl_engine;

/* Status codes. */
enum {
  DL_OK = 0,
  DL_SKIPPED = 1, /* nothing written: see dl_result.skip_reason */
  DL_E_IO = -1,
  DL_E_FORMAT = -2,      /* not a JPEG/HEIC file */
  DL_E_CORRUPT = -3,
  DL_E_UNSUPPORTED = -4, /* e.g. HDR HEIC */
  DL_E_TOO_LARGE = -5,
  DL_E_CANCELLED = -6,
  DL_E_ARGS = -7,
  DL_E_INTERNAL = -100,
};

/* Skip reasons (dl_result.skip_reason when status == DL_SKIPPED). */
enum {
  DL_SKIP_NONE = 0,
  DL_SKIP_ALREADY_OPTIMIZED = 1, /* carries the Diet Lumina marker */
  DL_SKIP_LOW_QUALITY = 2,       /* already heavily compressed */
  DL_SKIP_NO_GAIN = 3,           /* saving below min_saving */
  DL_SKIP_TOO_SMALL = 4,
  DL_SKIP_SECONDARY_IMAGES = 5,  /* HDR gain map / depth map / MPF: would be lost */
  DL_SKIP_CMYK = 6,
  DL_SKIP_TARGET_UNREACHABLE = 7 /* cannot reach quality target without growing */
};

enum { DL_LEVEL_MAX = 0, DL_LEVEL_HIGH = 1, DL_LEVEL_MEDIUM = 2 };
enum { DL_PROG_KEEP = 0, DL_PROG_NEVER = 1, DL_PROG_ALWAYS = 2 };
enum { DL_META_KEEP = 0, DL_META_STRIP_GPS = 1, DL_META_STRIP_ALL = 2 };
enum { DL_RESIZE_NONE = 0, DL_RESIZE_PERCENT = 1, DL_RESIZE_LONG_EDGE = 2,
       DL_RESIZE_BOX = 3, DL_RESIZE_MEGAPIXELS = 4 };
enum { DL_COLOR_AUTO = 0, /* JPEG: keep profile; HEIC: convert to sRGB */
       DL_COLOR_KEEP = 1, DL_COLOR_SRGB = 2 };
enum { DL_FORMAT_UNKNOWN = 0, DL_FORMAT_JPEG = 1, DL_FORMAT_HEIC = 2 };

typedef struct {
  uint32_t struct_size; /* = sizeof(dl_options) */
  int32_t level;
  int32_t progressive;
  int32_t metadata;
  int32_t resize_mode;
  uint32_t resize_a, resize_b; /* percent | long edge px | box w,h | megapixels*100 */
  int32_t color;
  int32_t skip_low_quality; /* skip JPEGs already heavily compressed */
  int32_t force;            /* ignore the "already optimized" marker */
  int32_t allow_secondary;  /* process files with gain/depth maps (they are dropped) */
  float min_saving;         /* 0.05 = 5% minimum saving, else DL_SKIP_NO_GAIN */
  /* Advanced (benchmark/tuning). 0 = level default. */
  float target_score;   /* SSIMULACRA2 target */
  float max_distance;   /* upper bound for the jpegli distance */
  int32_t full_metric;  /* 1 = score on the full image instead of a sampled mosaic */
} dl_options;

typedef struct {
  uint32_t struct_size; /* = sizeof(dl_result) */
  int32_t status;
  int32_t skip_reason;
  int32_t input_format;
  uint64_t in_bytes, out_bytes;
  float distance;      /* chosen jpegli distance */
  float score;         /* SSIMULACRA2 of the output vs (processed) input */
  int32_t estimated_input_quality; /* JPEG only, -1 unknown */
  uint32_t width, height;          /* output size */
  uint32_t iterations;
  double ms_decode, ms_search, ms_encode, ms_total;
  char message[256];
} dl_result;

/* Engine version, e.g. "0.2.0". Static storage, never free. */
DL_API const char* dl_version(void);

/* Fills `opts` with defaults (level HIGH, keep metadata/progressive, 5% min saving). */
DL_API void dl_options_default(dl_options* opts);

DL_API dl_engine* dl_engine_new(void);
DL_API void dl_engine_free(dl_engine* engine);

/* Optimizes a JPEG or converts a HEIC to an optimized JPEG.
 * On DL_OK, *out receives a buffer to release with dl_free_buffer().
 * `cancel` may be NULL; when non-NULL and set to non-zero from another thread the
 * call returns DL_E_CANCELLED as soon as possible. Returns result->status. */
DL_API int dl_optimize(dl_engine* engine, const uint8_t* in, size_t in_len,
                       const dl_options* opts, uint8_t** out, size_t* out_len,
                       dl_result* result, volatile int32_t* cancel);

DL_API void dl_free_buffer(uint8_t* buf);

/* SSIMULACRA2 score between two encoded images (JPEG/HEIC) of the same size.
 * Returns DL_OK and writes *score, or an error status. */
DL_API int dl_compare(const uint8_t* a, size_t a_len, const uint8_t* b, size_t b_len,
                      double* score);

/* SSIMULACRA2 score between two raw 8-bit interleaved RGB images (sRGB). */
DL_API int dl_compare_rgb8(uint32_t width, uint32_t height, const uint8_t* a, const uint8_t* b,
                           double* score);

/* Detects the format of a buffer (DL_FORMAT_*). */
DL_API int dl_detect_format(const uint8_t* data, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* DLUMINA_DLUMINA_H_ */
