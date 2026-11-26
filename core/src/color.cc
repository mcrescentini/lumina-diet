#include "color.h"

#include <lcms2.h>

#include <cmath>
#include <cstring>

namespace dl {
namespace {

struct Primaries {
  double rx, ry, gx, gy, bx, by, wx, wy;
};

bool PrimariesFor(int cicp, Primaries* p) {
  switch (cicp) {
    case 1: *p = {0.640, 0.330, 0.300, 0.600, 0.150, 0.060, 0.3127, 0.3290}; return true;
    case 9: *p = {0.708, 0.292, 0.170, 0.797, 0.131, 0.046, 0.3127, 0.3290}; return true;
    case 12: *p = {0.680, 0.320, 0.265, 0.690, 0.150, 0.060, 0.3127, 0.3290}; return true;
    case 11: *p = {0.680, 0.320, 0.265, 0.690, 0.150, 0.060, 0.314, 0.351}; return true;
    default: return false;
  }
}

std::vector<uint8_t> SaveProfile(cmsHPROFILE h) {
  std::vector<uint8_t> out;
  cmsUInt32Number len = 0;
  if (h && cmsSaveProfileToMem(h, nullptr, &len) && len > 0) {
    out.resize(len);
    if (!cmsSaveProfileToMem(h, out.data(), &len)) out.clear();
  }
  return out;
}

}  // namespace

std::vector<uint8_t> IccFromCicp(int primaries, int transfer) {
  Primaries p;
  if (!PrimariesFor(primaries, &p)) return {};
  // Transfer: sRGB (13), BT.709/601 (1, 6, 14, 15) -> modelled with the sRGB curve,
  // which is what viewers do in practice for SDR stills. HDR curves unsupported.
  if (transfer == 16 || transfer == 18) return {};
  cmsCIExyY white = {p.wx, p.wy, 1.0};
  cmsCIExyYTRIPLE prim = {{p.rx, p.ry, 1.0}, {p.gx, p.gy, 1.0}, {p.bx, p.by, 1.0}};
  const cmsFloat64Number srgb_params[5] = {2.4, 1.0 / 1.055, 0.055 / 1.055, 1.0 / 12.92,
                                           0.04045};
  cmsToneCurve* curve = cmsBuildParametricToneCurve(nullptr, 4, srgb_params);
  cmsToneCurve* curves[3] = {curve, curve, curve};
  cmsHPROFILE h = cmsCreateRGBProfile(&white, &prim, curves);
  if (h) {
    const char* desc = primaries == 12   ? "Display P3"
                       : primaries == 9  ? "BT.2020 (sRGB TRC)"
                       : primaries == 11 ? "DCI-P3 (sRGB TRC)"
                                         : "sRGB";
    cmsMLU* mlu = cmsMLUalloc(nullptr, 1);
    cmsMLUsetASCII(mlu, "en", "US", desc);
    cmsWriteTag(h, cmsSigProfileDescriptionTag, mlu);
    cmsMLUfree(mlu);
  }
  std::vector<uint8_t> out = SaveProfile(h);
  if (h) cmsCloseProfile(h);
  cmsFreeToneCurve(curve);
  return out;
}

bool IsSrgbLike(const std::vector<uint8_t>& icc) {
  if (icc.empty()) return true;
  cmsHPROFILE h = cmsOpenProfileFromMem(icc.data(), static_cast<cmsUInt32Number>(icc.size()));
  if (!h) return true;  // unreadable profile: treat as sRGB (what viewers will do)
  bool srgb = false;
  if (cmsGetColorSpace(h) == cmsSigRgbData) {
    // Compare red/green/blue colorants against sRGB (D50-adapted) within tolerance.
    const auto* r = static_cast<cmsCIEXYZ*>(cmsReadTag(h, cmsSigRedColorantTag));
    const auto* g = static_cast<cmsCIEXYZ*>(cmsReadTag(h, cmsSigGreenColorantTag));
    const auto* b = static_cast<cmsCIEXYZ*>(cmsReadTag(h, cmsSigBlueColorantTag));
    if (r && g && b) {
      auto near = [](const cmsCIEXYZ* c, double x, double y, double z) {
        return std::fabs(c->X - x) < 0.01 && std::fabs(c->Y - y) < 0.01 &&
               std::fabs(c->Z - z) < 0.01;
      };
      srgb = near(r, 0.4361, 0.2225, 0.0139) && near(g, 0.3851, 0.7169, 0.0971) &&
             near(b, 0.1431, 0.0606, 0.7141);
    }
  } else {
    srgb = true;  // gray etc.: nothing to convert
  }
  cmsCloseProfile(h);
  return srgb;
}

std::string ConvertToSrgb(Image* image, std::vector<uint8_t>* icc) {
  if (icc->empty() || image->channels != 3) return "";
  cmsHPROFILE src = cmsOpenProfileFromMem(icc->data(), static_cast<cmsUInt32Number>(icc->size()));
  if (!src) return "unreadable ICC profile";
  if (cmsGetColorSpace(src) != cmsSigRgbData) {
    cmsCloseProfile(src);
    return "";
  }
  cmsHPROFILE dst = cmsCreate_sRGBProfile();
  const cmsUInt32Number fmt = image->bytes_per_sample == 2 ? TYPE_RGB_16 : TYPE_RGB_8;
  cmsHTRANSFORM t = cmsCreateTransform(src, fmt, dst, fmt, INTENT_PERCEPTUAL,
                                       cmsFLAGS_BLACKPOINTCOMPENSATION);
  cmsCloseProfile(src);
  cmsCloseProfile(dst);
  if (!t) return "cannot build color transform";
  for (uint32_t y = 0; y < image->height; ++y) {
    cmsDoTransform(t, image->row(y), image->row(y), image->width);
  }
  cmsDeleteTransform(t);
  icc->clear();
  return "";
}

}  // namespace dl
