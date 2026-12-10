find_package(PkgConfig REQUIRED)
pkg_check_modules(LCMS2 REQUIRED IMPORTED_TARGET lcms2)
pkg_check_modules(LIBHEIF REQUIRED IMPORTED_TARGET libheif)
pkg_check_modules(LIBJPEG REQUIRED IMPORTED_TARGET libjpeg)

add_library(dlumina STATIC
  src/dlumina.cc
  src/image.cc
  src/exif.cc
  src/jpeg_io.cc
  src/jpeg_decode.cc
  src/heif_io.cc
  src/color.cc
  src/resize.cc
  src/ssim2.cc
  src/optimizer.cc
)
target_include_directories(dlumina
  PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
# jpegli headers only for the encoder TU (its jpeglib.h must not mix with libjpeg-turbo's).
set_source_files_properties(src/jpeg_io.cc PROPERTIES
  INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/third_party/jpegli;${PROJECT_BINARY_DIR}/third_party/jpegli/lib/include/jpegli")
target_compile_definitions(dlumina PRIVATE DL_ENGINE_VERSION="${PROJECT_VERSION}")
target_link_libraries(dlumina PRIVATE $<LINK_ONLY:jpegli-static> PkgConfig::LCMS2 PkgConfig::LIBHEIF PkgConfig::LIBJPEG)
set_target_properties(dlumina PROPERTIES CXX_VISIBILITY_PRESET hidden)
if(MSVC)
  target_compile_options(dlumina PRIVATE /W4 /WX)
else()
  target_compile_options(dlumina PRIVATE -Wall -Wextra -Werror)
endif()

# Tool: benchmark / batch CLI for tuning.
add_executable(dlumina-bench tools/dlumina_bench.cc)
target_link_libraries(dlumina-bench PRIVATE dlumina)

find_package(GTest QUIET)
if(DL_BUILD_TESTS AND NOT GTest_FOUND)
  message(STATUS "googletest not found: core tests are not built")
endif()
if(DL_BUILD_TESTS AND GTest_FOUND)
  add_executable(dlumina_tests
    tests/version_test.cc
    tests/exif_test.cc
    tests/pipeline_test.cc
    tests/robustness_test.cc
  )
  target_include_directories(dlumina_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  target_compile_definitions(dlumina_tests PRIVATE
    DL_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
  target_link_libraries(dlumina_tests PRIVATE dlumina GTest::gtest_main)
  include(GoogleTest)
  gtest_discover_tests(dlumina_tests DISCOVERY_TIMEOUT 60)
endif()

# Combine libdlumina + jpegli into one static archive for cgo.
set(DL_COMBINED ${CMAKE_CURRENT_BINARY_DIR}/libdlumina_all.a)
if(APPLE)
  add_custom_command(OUTPUT ${DL_COMBINED}
    COMMAND libtool -static -o ${DL_COMBINED} $<TARGET_FILE:dlumina> $<TARGET_FILE:jpegli-static>
    DEPENDS dlumina jpegli-static)
else()
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/combine.mri.in
    "CREATE ${DL_COMBINED}\nADDLIB $<TARGET_FILE:dlumina>\nADDLIB $<TARGET_FILE:jpegli-static>\nSAVE\nEND\n")
  file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/combine.mri
    INPUT ${CMAKE_CURRENT_BINARY_DIR}/combine.mri.in)
  add_custom_command(OUTPUT ${DL_COMBINED}
    COMMAND ${CMAKE_AR} -M < ${CMAKE_CURRENT_BINARY_DIR}/combine.mri
    DEPENDS dlumina jpegli-static)
endif()
add_custom_target(dlumina_all ALL DEPENDS ${DL_COMBINED})

# libFuzzer target (clang on Linux; Apple clang does not ship libFuzzer).
if(DL_FUZZ)
  add_executable(fuzz_optimize fuzz/fuzz_optimize.cc)
  target_compile_options(fuzz_optimize PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_options(fuzz_optimize PRIVATE -fsanitize=fuzzer,address,undefined)
  target_link_libraries(fuzz_optimize PRIVATE dlumina)
endif()
