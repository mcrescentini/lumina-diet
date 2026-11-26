#include <gtest/gtest.h>

#include <cstring>

#include "dlumina/dlumina.h"

TEST(Version, NotEmpty) {
  ASSERT_NE(dl_version(), nullptr);
  EXPECT_GT(std::strlen(dl_version()), 0u);
}

TEST(Engine, CreateAndFree) {
  dl_engine* e = dl_engine_new();
  ASSERT_NE(e, nullptr);
  dl_engine_free(e);
  dl_engine_free(nullptr);  // must be a no-op
}
