#include "jpeg_io.h"

#include <csetjmp>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "lib/jpegli/encode.h"

namespace dl {

const char kMarkerPrefix[] = "DietLumina ";

namespace {

constexpr char kExifHeader[] = "Exif\0\0";  // 6 bytes
constexpr size_t kExifHeaderLen = 6;
constexpr char kXmpHeader[] = "http://ns.adobe.com/xap/1.0/";  // + NUL = 29 bytes
constexpr size_t kXmpHeaderLen = 29;
constexpr size_t kMaxMarkerPayload = 65533;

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

const char* EncodeImpl(const Image* image, const Metadata* meta, const EncodeParams* p,
                       ErrorCtx* err, unsigned char** buf, unsigned long* len) {
  jpeg_compress_struct cinfo;
  std::memset(&cinfo, 0, sizeof(cinfo));
  cinfo.err = jpegli_std_error(&err->pub);
  err->pub.error_exit = ErrorExit;
  err->pub.output_message = SilentOutput;
  if (setjmp(err->env)) {
    jpegli_destroy_compress(&cinfo);
    return err->message;
  }
  jpegli_create_compress(&cinfo);
  jpegli_mem_dest(&cinfo, buf, len);
  cinfo.image_width = image->width;
  cinfo.image_height = image->height;
  cinfo.input_components = static_cast<int>(image->channels);
  cinfo.in_color_space = image->channels == 1 ? JCS_GRAYSCALE : JCS_RGB;
  jpegli_set_input_format(&cinfo, image->bytes_per_sample == 2 ? JPEGLI_TYPE_UINT16
                                                                : JPEGLI_TYPE_UINT8,
                          JPEGLI_NATIVE_ENDIAN);
  jpegli_set_defaults(&cinfo);
  jpegli_set_distance(&cinfo, p->distance, TRUE);
  jpegli_set_progressive_level(&cinfo, p->progressive ? 2 : 0);
  cinfo.optimize_coding = TRUE;
  if (!p->adaptive_quant) jpegli_enable_adaptive_quantization(&cinfo, FALSE);
  for (int c = 0; c < cinfo.num_components; ++c) {
    const bool luma_420 = c == 0 && p->subsample_420 && cinfo.num_components == 3;
    cinfo.comp_info[c].h_samp_factor = luma_420 ? 2 : 1;
    cinfo.comp_info[c].v_samp_factor = luma_420 ? 2 : 1;
  }
  jpegli_start_compress(&cinfo, TRUE);

  if (meta) {
    // APP0 (JFIF, keeps DPI) first, then EXIF, ICC, XMP, other markers.
    for (const Marker& m : meta->other) {
      if (m.code == JPEG_APP0 && m.payload.size() <= kMaxMarkerPayload) {
        jpegli_write_marker(&cinfo, m.code, m.payload.data(),
                            static_cast<unsigned int>(m.payload.size()));
      }
    }
    if (!meta->exif.empty() && meta->exif.size() + kExifHeaderLen <= kMaxMarkerPayload) {
      jpegli_write_m_header(&cinfo, JPEG_APP0 + 1,
                            static_cast<unsigned int>(meta->exif.size() + kExifHeaderLen));
      for (size_t i = 0; i < kExifHeaderLen; ++i) jpegli_write_m_byte(&cinfo, kExifHeader[i]);
      for (uint8_t b : meta->exif) jpegli_write_m_byte(&cinfo, b);
    }
    if (!meta->icc.empty()) {
      jpegli_write_icc_profile(&cinfo, meta->icc.data(),
                               static_cast<unsigned int>(meta->icc.size()));
    }
    if (!meta->xmp.empty() && meta->xmp.size() + kXmpHeaderLen <= kMaxMarkerPayload) {
      jpegli_write_m_header(&cinfo, JPEG_APP0 + 1,
                            static_cast<unsigned int>(meta->xmp.size() + kXmpHeaderLen));
      for (size_t i = 0; i < kXmpHeaderLen; ++i) jpegli_write_m_byte(&cinfo, kXmpHeader[i]);
      for (uint8_t b : meta->xmp) jpegli_write_m_byte(&cinfo, b);
    }
    for (const Marker& m : meta->other) {
      if (m.code != JPEG_APP0 && m.payload.size() <= kMaxMarkerPayload) {
        jpegli_write_marker(&cinfo, m.code, m.payload.data(),
                            static_cast<unsigned int>(m.payload.size()));
      }
    }
  }
  if (p->write_marker && !p->marker_text.empty()) {
    jpegli_write_marker(&cinfo, JPEG_COM,
                        reinterpret_cast<const JOCTET*>(p->marker_text.data()),
                        static_cast<unsigned int>(p->marker_text.size()));
  }

  while (cinfo.next_scanline < cinfo.image_height) {
    JSAMPROW row = const_cast<JSAMPROW>(image->row(cinfo.next_scanline));
    jpegli_write_scanlines(&cinfo, &row, 1);
  }
  jpegli_finish_compress(&cinfo);
  jpegli_destroy_compress(&cinfo);
  return nullptr;
}

}  // namespace

std::string EncodeJpeg(const Image& image, const Metadata* meta, const EncodeParams& p,
                       std::vector<uint8_t>* out) {
  ErrorCtx err;
  std::memset(&err, 0, sizeof(err));
  unsigned char* buf = nullptr;
  unsigned long len = 0;
  const char* e = EncodeImpl(&image, meta, &p, &err, &buf, &len);
  if (e) {
    std::free(buf);
    return e[0] ? std::string(e) : std::string("JPEG encode failed");
  }
  out->assign(buf, buf + len);
  std::free(buf);
  return "";
}

}  // namespace dl
