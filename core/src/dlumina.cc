#include "dlumina/dlumina.h"

#include <new>

struct dl_engine {
  int reserved = 0;
};

extern "C" {

const char* dl_version(void) { return DL_VERSION_STRING; }

dl_engine* dl_engine_new(void) {
  try {
    return new dl_engine();
  } catch (...) {
    return nullptr;
  }
}

void dl_engine_free(dl_engine* engine) { delete engine; }

}  // extern "C"
