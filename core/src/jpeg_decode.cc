// JPEG decoding through libjpeg-turbo: candidates and originals are decoded the
// way ordinary viewers decode them, so quality scores reflect what users see.
#include <csetjmp>
#include <cstddef>
#include <cstdio>
// jpeglib.h needs size_t/FILE declared first.
#include <jpeglib.h>
#include <cstdlib>
#include <cstring>

#include "exif.h"
#include "jpeg_io.h"

namespace dl {

namespace {

constexpr char kExifHeader[] = "Exif\0\0";  // 6 bytes
constexpr size_t kExifHeaderLen = 6;
constexpr char kXmpHeader[] = "http://ns.adobe.com/xap/1.0/";  // + NUL = 29 bytes
constexpr size_t kXmpHeaderLen = 29;

// Standard JPEG luminance quantization table (Annex K), natural order.
constexpr int kStdLuma[64] = {16, 11, 10, 16, 24,  40,  51,  61,  12, 12, 14, 19, 26,
                              58, 60, 55, 14, 13,  16,  24,  40,  57, 69, 56, 14, 17,
                              22, 29, 51, 87, 80,  62,  18,  22,  37, 56, 68, 109, 103,
                              77, 24, 35, 55, 64,  81,  104, 113, 92, 49, 64, 78,  87,
                              103, 121, 120, 101, 72, 92,  95,  98, 112, 100, 103, 99};

struct ErrorCtx {
  jpeg_error_mgr pub;
  jmp_buf env;
  char message[JMSG_LENGTH_MAX];
};

void ErrorExit(j_common_ptr cinfo) {
  ErrorCtx* ctx = reinterpret_cast<ErrorCtx*>(cinfo->err);
  (*cinfo->err->format_message)(cinfo, ctx->message);
  longjmp(ctx->env, 1);
}
void SilentOutput(j_common_ptr) {}

int EstimateQuality(const JQUANT_TBL* t) {
  if (!t) return -1;
  double sum = 0, std = 0;
  for (int i = 0; i < 64; ++i) {
    sum += t->quantval[i];
    std += kStdLuma[i];
  }
  const double scale = sum * 100.0 / std;  // IJG scale factor (percent)
  if (scale <= 0) return 100;
  int q = scale <= 100 ? int((200.0 - scale) / 2.0 + 0.5) : int(5000.0 / scale + 0.5);
  if (q < 1) q = 1;
  if (q > 100) q = 100;
  return q;
}

bool StartsWith(const std::vector<uint8_t>& v, const char* prefix, size_t n) {
  return v.size() >= n && std::memcmp(v.data(), prefix, n) == 0;
}

// Collects saved markers into Metadata/JpegInfo. Plain C++ (no jpegli calls that can fail).
void CollectMarkers(jpeg_decompress_struct* cinfo, Metadata* meta, JpegInfo* info) {
  for (jpeg_saved_marker_ptr m = cinfo->marker_list; m; m = m->next) {
    std::vector<uint8_t> p(m->data, m->data + m->data_length);
    const int code = m->marker;
    if (code == JPEG_APP0 + 1 && StartsWith(p, kExifHeader, kExifHeaderLen)) {
      if (meta->exif.empty()) meta->exif.assign(p.begin() + kExifHeaderLen, p.end());
      continue;
    }
    if (code == JPEG_APP0 + 1 && StartsWith(p, kXmpHeader, kXmpHeaderLen)) {
      if (meta->xmp.empty()) meta->xmp.assign(p.begin() + kXmpHeaderLen, p.end());
      continue;
    }
    if (code == JPEG_APP0 + 2 && StartsWith(p, "ICC_PROFILE", 12)) continue;  // via read_icc
    if (code == JPEG_APP0 + 2 && StartsWith(p, "MPF", 4)) {
      info->has_secondary_images = true;
      continue;
    }
    if (code == JPEG_APP0 + 14) continue;  // Adobe: we re-encode as YCbCr
    if (code == JPEG_COM && StartsWith(p, kMarkerPrefix, std::strlen(kMarkerPrefix))) {
      info->optimized_marker = true;
      continue;
    }
    meta->other.push_back(Marker{code, std::move(p)});
  }
}

// setjmp-protected decode. Only trivially destructible locals in this frame.
const char* DecodeImpl(const uint8_t* data, size_t size, bool want_pixels, Image* image,
                       Metadata* meta, JpegInfo* info, ErrorCtx* err,
                       size_t* trailing_bytes) {
  jpeg_decompress_struct cinfo;
  std::memset(&cinfo, 0, sizeof(cinfo));
  cinfo.err = jpeg_std_error(&err->pub);
  err->pub.error_exit = ErrorExit;
  err->pub.output_message = SilentOutput;
  if (setjmp(err->env)) {
    jpeg_destroy_decompress(&cinfo);
    return err->message;
  }
  jpeg_create_decompress(&cinfo);
  jpeg_mem_src(&cinfo, data, static_cast<unsigned long>(size));
  for (int i = 0; i < 16; ++i) jpeg_save_markers(&cinfo, JPEG_APP0 + i, 0xFFFF);
  jpeg_save_markers(&cinfo, JPEG_COM, 0xFFFF);
  jpeg_read_header(&cinfo, TRUE);

  info->width = cinfo.image_width;
  info->height = cinfo.image_height;
  info->progressive = jpeg_has_multiple_scans(&cinfo);
  info->cmyk = cinfo.jpeg_color_space == JCS_CMYK || cinfo.jpeg_color_space == JCS_YCCK;
  info->estimated_quality = EstimateQuality(cinfo.quant_tbl_ptrs[0]);
  if (cinfo.num_components >= 1) {
    info->chroma_h = cinfo.comp_info[0].h_samp_factor;
    info->chroma_v = cinfo.comp_info[0].v_samp_factor;
  }
  CollectMarkers(&cinfo, meta, info);
  JOCTET* icc = nullptr;
  unsigned int icc_len = 0;
  if (jpeg_read_icc_profile(&cinfo, &icc, &icc_len) && icc) {
    meta->icc.assign(icc, icc + icc_len);
    std::free(icc);
  }

  if (!want_pixels || info->cmyk) {
    jpeg_destroy_decompress(&cinfo);
    return nullptr;
  }

  const bool gray = cinfo.num_components == 1;
  cinfo.out_color_space = gray ? JCS_GRAYSCALE : JCS_RGB;
  jpeg_start_decompress(&cinfo);
  image->Allocate(cinfo.output_width, cinfo.output_height, gray ? 1 : 3, 1);
  while (cinfo.output_scanline < cinfo.output_height) {
    JSAMPROW row = image->row(cinfo.output_scanline);
    jpeg_read_scanlines(&cinfo, &row, 1);
  }
  jpeg_finish_decompress(&cinfo);
  *trailing_bytes = cinfo.src ? cinfo.src->bytes_in_buffer : 0;
  jpeg_destroy_decompress(&cinfo);
  return nullptr;
}

}  // namespace

std::string DecodeJpeg(const uint8_t* data, size_t size, bool want_pixels, Image* image,
                       Metadata* meta, JpegInfo* info) {
  if (size < 4 || data[0] != 0xFF || data[1] != 0xD8) return "not a JPEG file";
  ErrorCtx err;
  std::memset(&err, 0, sizeof(err));
  size_t trailing = 0;
  Image tmp;
  const char* e = DecodeImpl(data, size, want_pixels, image ? image : &tmp, meta, info, &err,
                             &trailing);
  if (e) return e[0] ? std::string(e) : std::string("corrupt JPEG");
  // Anything substantial after EOI (e.g. an embedded second JPEG) is a secondary image.
  if (trailing > 64) info->has_secondary_images = true;
  meta->orientation = ExifGetOrientation(meta->exif);
  return "";
}

}  // namespace dl
