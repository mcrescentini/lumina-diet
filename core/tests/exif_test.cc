#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

#include "exif.h"

namespace {

void Put16(std::vector<uint8_t>& v, size_t o, uint16_t x) {
  v[o] = x & 0xFF;
  v[o + 1] = x >> 8;
}
void Put32(std::vector<uint8_t>& v, size_t o, uint32_t x) {
  for (int i = 0; i < 4; ++i) v[o + i] = (x >> (8 * i)) & 0xFF;
}

// Little-endian TIFF: IFD0 {Orientation=6, GPSIFD->g}, GPS IFD {GPSLatitude RATIONAL x3}.
std::vector<uint8_t> MakeTiff() {
  std::vector<uint8_t> t(128, 0);
  t[0] = 'I';
  t[1] = 'I';
  Put16(t, 2, 42);
  Put32(t, 4, 8);
  Put16(t, 8, 2);  // 2 entries
  Put16(t, 10, 0x0112); Put16(t, 12, 3); Put32(t, 14, 1); Put16(t, 18, 6);
  Put16(t, 22, 0x8825); Put16(t, 24, 4); Put32(t, 26, 1); Put32(t, 30, 40);
  Put32(t, 34, 0);  // next IFD
  Put16(t, 40, 1);  // GPS IFD: 1 entry
  Put16(t, 42, 0x0002); Put16(t, 44, 5); Put32(t, 46, 3); Put32(t, 50, 64);
  for (int i = 0; i < 24; ++i) t[64 + i] = uint8_t(0xA0 + i);  // fake rationals
  return t;
}

}  // namespace

TEST(Exif, Orientation) {
  auto t = MakeTiff();
  EXPECT_EQ(dl::ExifGetOrientation(t), 6);
  ASSERT_TRUE(dl::ExifSetOrientation(t, 1));
  EXPECT_EQ(dl::ExifGetOrientation(t), 1);
}

TEST(Exif, GarbageIsSafe) {
  std::vector<uint8_t> g = {'I', 'I', 42, 0, 0xFF, 0xFF, 0xFF, 0x7F};
  EXPECT_EQ(dl::ExifGetOrientation(g), 1);
  EXPECT_FALSE(dl::ExifStripGps(g));
  std::vector<uint8_t> empty;
  EXPECT_EQ(dl::ExifGetOrientation(empty), 1);
}

TEST(Exif, StripGps) {
  auto t = MakeTiff();
  ASSERT_TRUE(dl::ExifStripGps(t));
  for (int i = 0; i < 24; ++i) EXPECT_EQ(t[64 + i], 0) << i;
  EXPECT_EQ(t[40], 0);
  EXPECT_EQ(t[41], 0);
  EXPECT_EQ(dl::ExifGetOrientation(t), 6);  // untouched
}

TEST(Xmp, StripGps) {
  std::string x =
      "<rdf:Description exif:GPSLatitude=\"45,30N\" exif:DateTimeOriginal=\"2024\">"
      "<exif:GPSLongitude>9,10E</exif:GPSLongitude><exif:GPSAltitudeRef/></rdf:Description>";
  std::vector<uint8_t> v(x.begin(), x.end());
  ASSERT_TRUE(dl::XmpStripGps(v));
  std::string r(v.begin(), v.end());
  EXPECT_EQ(r.find("GPS"), std::string::npos) << r;
  EXPECT_NE(r.find("DateTimeOriginal"), std::string::npos);
}
