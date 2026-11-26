#include "exif.h"

#include <cstring>
#include <regex>
#include <string>

namespace dl {
namespace {

class Tiff {
 public:
  explicit Tiff(std::vector<uint8_t>& d) : d_(d) {
    if (d_.size() < 8) return;
    if (d_[0] == 'I' && d_[1] == 'I') {
      le_ = true;
    } else if (d_[0] == 'M' && d_[1] == 'M') {
      le_ = false;
    } else {
      return;
    }
    if (U16(2) != 42) return;
    ifd0_ = U32(4);
    ok_ = ifd0_ + 2 <= d_.size();
  }
  bool ok() const { return ok_; }
  uint32_t ifd0() const { return ifd0_; }

  bool In(size_t off, size_t len) const { return off <= d_.size() && len <= d_.size() - off; }
  uint16_t U16(size_t o) const {
    if (!In(o, 2)) return 0;
    return le_ ? uint16_t(d_[o] | d_[o + 1] << 8) : uint16_t(d_[o] << 8 | d_[o + 1]);
  }
  uint32_t U32(size_t o) const {
    if (!In(o, 4)) return 0;
    return le_ ? uint32_t(d_[o]) | uint32_t(d_[o + 1]) << 8 | uint32_t(d_[o + 2]) << 16 |
                     uint32_t(d_[o + 3]) << 24
               : uint32_t(d_[o]) << 24 | uint32_t(d_[o + 1]) << 16 | uint32_t(d_[o + 2]) << 8 |
                     uint32_t(d_[o + 3]);
  }
  void W16(size_t o, uint16_t v) {
    if (!In(o, 2)) return;
    if (le_) {
      d_[o] = v & 0xFF;
      d_[o + 1] = v >> 8;
    } else {
      d_[o] = v >> 8;
      d_[o + 1] = v & 0xFF;
    }
  }

  // Returns the offset of the 12-byte entry for `tag` in the IFD at `ifd`, or 0.
  size_t FindEntry(uint32_t ifd, uint16_t tag) const {
    if (!In(ifd, 2)) return 0;
    const uint16_t n = U16(ifd);
    for (uint16_t i = 0; i < n; ++i) {
      const size_t e = ifd + 2 + size_t(i) * 12;
      if (!In(e, 12)) return 0;
      if (U16(e) == tag) return e;
    }
    return 0;
  }

  static size_t TypeSize(uint16_t type) {
    switch (type) {
      case 1: case 2: case 6: case 7: return 1;
      case 3: case 8: return 2;
      case 4: case 9: case 11: return 4;
      case 5: case 10: case 12: return 8;
      default: return 0;
    }
  }

  std::vector<uint8_t>& data() { return d_; }

 private:
  std::vector<uint8_t>& d_;
  bool le_ = true;
  bool ok_ = false;
  uint32_t ifd0_ = 0;
};

constexpr uint16_t kTagOrientation = 0x0112;
constexpr uint16_t kTagGpsIfd = 0x8825;

}  // namespace

int ExifGetOrientation(const std::vector<uint8_t>& tiff) {
  std::vector<uint8_t> copy = tiff;  // Tiff wants a mutable ref; data is small.
  Tiff t(copy);
  if (!t.ok()) return 1;
  const size_t e = t.FindEntry(t.ifd0(), kTagOrientation);
  if (!e || t.U16(e + 2) != 3) return 1;
  const int v = t.U16(e + 8);
  return (v >= 1 && v <= 8) ? v : 1;
}

bool ExifSetOrientation(std::vector<uint8_t>& tiff, int orientation) {
  Tiff t(tiff);
  if (!t.ok()) return false;
  const size_t e = t.FindEntry(t.ifd0(), kTagOrientation);
  if (!e || t.U16(e + 2) != 3) return false;
  t.W16(e + 8, uint16_t(orientation));
  return true;
}

bool ExifStripGps(std::vector<uint8_t>& tiff) {
  Tiff t(tiff);
  if (!t.ok()) return false;
  const size_t ptr = t.FindEntry(t.ifd0(), kTagGpsIfd);
  if (!ptr) return false;
  const uint32_t gps = t.U32(ptr + 8);
  if (!t.In(gps, 2)) return false;
  const uint16_t n = t.U16(gps);
  for (uint16_t i = 0; i < n; ++i) {
    const size_t e = gps + 2 + size_t(i) * 12;
    if (!t.In(e, 12)) break;
    const size_t bytes = Tiff::TypeSize(t.U16(e + 2)) * size_t(t.U32(e + 4));
    if (bytes > 4) {
      const uint32_t off = t.U32(e + 8);
      if (t.In(off, bytes)) std::memset(t.data().data() + off, 0, bytes);
    }
    std::memset(t.data().data() + e, 0, 12);
  }
  t.W16(gps, 0);  // empty IFD
  return true;
}

bool XmpStripGps(std::vector<uint8_t>& xmp) {
  std::string s(xmp.begin(), xmp.end());
  const std::string before = s;
  // Element form: <exif:GPSLatitude>...</exif:GPSLatitude> (possibly nested rdf).
  static const std::regex kElem(R"(<exif:(GPS\w+)\b[^>]*>[\s\S]*?</exif:\1>)");
  static const std::regex kSelfClosing(R"(<exif:GPS\w+\b[^>]*/>)");
  static const std::regex kAttr(R"(\s+exif:GPS\w+\s*=\s*("[^"]*"|'[^']*'))");
  s = std::regex_replace(s, kElem, "");
  s = std::regex_replace(s, kSelfClosing, "");
  s = std::regex_replace(s, kAttr, "");
  if (s == before) return false;
  xmp.assign(s.begin(), s.end());
  return true;
}

}  // namespace dl
