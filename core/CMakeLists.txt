add_library(dlumina STATIC
  src/dlumina.cc
)
target_include_directories(dlumina PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_definitions(dlumina PRIVATE DL_VERSION_STRING="${PROJECT_VERSION}")
set_target_properties(dlumina PROPERTIES CXX_VISIBILITY_PRESET hidden)
if(MSVC)
  target_compile_options(dlumina PRIVATE /W4 /WX)
else()
  target_compile_options(dlumina PRIVATE -Wall -Wextra -Werror)
endif()

if(DL_BUILD_TESTS)
  find_package(GTest REQUIRED)
  add_executable(dlumina_tests tests/version_test.cc)
  target_link_libraries(dlumina_tests PRIVATE dlumina GTest::gtest_main)
  include(GoogleTest)
  gtest_discover_tests(dlumina_tests)
endif()
