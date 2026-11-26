/* Diet Lumina core engine — public C API.
 * Stable ABI boundary between the C++ engine and the Go application. */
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
  DL_SKIPPED = 1,
  DL_E_IO = -1,
  DL_E_FORMAT = -2,
  DL_E_CORRUPT = -3,
  DL_E_UNSUPPORTED = -4,
  DL_E_TOO_LARGE = -5,
  DL_E_CANCELLED = -6,
  DL_E_INTERNAL = -100,
};

/* Engine version, e.g. "0.1.0". Static storage, never free. */
DL_API const char* dl_version(void);

/* Create / destroy an engine. One engine per worker thread; not thread-safe. */
DL_API dl_engine* dl_engine_new(void);
DL_API void dl_engine_free(dl_engine* engine);

#ifdef __cplusplus
}
#endif

#endif /* DLUMINA_DLUMINA_H_ */
