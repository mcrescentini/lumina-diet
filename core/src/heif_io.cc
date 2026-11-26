#include "heif_io.h"

#include <libheif/heif.h>

#include <cstring>
#include <memory>
#include <vector>

#include "color.h"
#include "exif.h"

#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif

namespace dl {
namespace {

struct HeifLib {
  HeifLib() { heif_init(nullptr); }
  ~HeifLib() { heif_deinit(); }
};
void EnsureInit() { static HeifLib lib; }

struct CtxDel {
  void operator()(heif_context* p) const { heif_context_free(p); }
};
struct HandleDel {
  void operator()(heif_image_handle* p) const { heif_image_handle_release(p); }
};
struct ImgDel {
  void operator()(heif_image* p) const { heif_image_release(p); }
};
using CtxPtr = std::unique_ptr<heif_context, CtxDel>;
using HandlePtr = std::unique_ptr<heif_image_handle, HandleDel>;
using ImgPtr = std::unique_ptr<heif_image, ImgDel>;

void ReadMetadata(const heif_image_handle* h, Metadata* meta) {
  const int n = heif_image_handle_get_number_of_metadata_blocks(h, nullptr);
  if (n <= 0) return;
  std::vector<heif_item_id> ids(static_cast<size_t>(n));
  heif_image_handle_get_list_of_metadata_block_IDs(h, nullptr, ids.data(), n);
  for (heif_item_id id : ids) {
    const char* type = heif_image_handle_get_metadata_type(h, id);
    const char* ctype = heif_image_handle_get_metadata_content_type(h, id);
    const size_t size = heif_image_handle_get_metadata_size(h, id);
    if (size == 0 || size > (16u << 20)) continue;
    std::vector<uint8_t> buf(size);
    if (heif_image_handle_get_metadata(h, id, buf.data()).code != heif_error_Ok) continue;
    if (type && std::strcmp(type, "Exif") == 0 && meta->exif.empty() && size > 4) {
      // HEIF Exif item: 4-byte big-endian offset to the TIFF header, then data.
      const uint32_t off = uint32_t(buf[0]) << 24 | uint32_t(buf[1]) << 16 |
                           uint32_t(buf[2]) << 8 | uint32_t(buf[3]);
      const size_t start = size_t(4) + off;
      if (start < size) meta->exif.assign(buf.begin() + long(start), buf.end());
    } else if (type && std::strcmp(type, "mime") == 0 && ctype &&
               std::strcmp(ctype, "application/rdf+xml") == 0 && meta->xmp.empty()) {
      meta->xmp = std::move(buf);
    }
  }
}

void ReadColor(const heif_image_handle* h, Metadata* meta, HeifInfo* info) {
  const heif_color_profile_type t = heif_image_handle_get_color_profile_type(h);
  if (t == heif_color_profile_type_prof || t == heif_color_profile_type_rICC) {
    const size_t n = heif_image_handle_get_raw_color_profile_size(h);
    if (n > 0) {
      meta->icc.resize(n);
      if (heif_image_handle_get_raw_color_profile(h, meta->icc.data()).code != heif_error_Ok) {
        meta->icc.clear();
      }
    }
  }
  heif_color_profile_nclx* nclx = nullptr;
  if (heif_image_handle_get_nclx_color_profile(h, &nclx).code == heif_error_Ok && nclx) {
    const int tc = nclx->transfer_characteristics;
    if (tc == 16 || tc == 18) info->hdr = true;
    if (meta->icc.empty() && nclx->color_primaries != 1 && nclx->color_primaries != 2) {
      meta->icc = IccFromCicp(nclx->color_primaries, tc);
    }
    heif_nclx_color_profile_free(nclx);
  }
}

}  // namespace

bool IsHeif(const uint8_t* d, size_t n) {
  if (n < 12 || std::memcmp(d + 4, "ftyp", 4) != 0) return false;
  static const char* kBrands[] = {"heic", "heix", "heim", "heis", "hevc",
                                  "hevx", "mif1", "msf1", "heif"};
  for (const char* b : kBrands) {
    if (std::memcmp(d + 8, b, 4) == 0) return true;
  }
  return false;
}

std::string DecodeHeif(const uint8_t* data, size_t size, Image* image, Metadata* meta,
                       HeifInfo* info) {
  EnsureInit();
  CtxPtr ctx(heif_context_alloc());
  if (!ctx) return "out of memory";
  heif_error err = heif_context_read_from_memory_without_copy(ctx.get(), data, size, nullptr);
  if (err.code != heif_error_Ok) return std::string("HEIF: ") + err.message;
  info->extra_images = heif_context_get_number_of_top_level_images(ctx.get()) - 1;

  heif_image_handle* raw = nullptr;
  err = heif_context_get_primary_image_handle(ctx.get(), &raw);
  HandlePtr handle(raw);
  if (err.code != heif_error_Ok) return std::string("HEIF: ") + err.message;

  const int bits = heif_image_handle_get_luma_bits_per_pixel(handle.get());
  info->bit_depth = bits > 0 ? bits : 8;
  const bool high = info->bit_depth > 8;
  ReadMetadata(handle.get(), meta);
  ReadColor(handle.get(), meta, info);

  heif_decoding_options* opts = heif_decoding_options_alloc();
  opts->ignore_transformations = 0;  // apply irot/imir/clap: output is upright
  heif_image* raw_img = nullptr;
  err = heif_decode_image(handle.get(), &raw_img, heif_colorspace_RGB,
                          high ? heif_chroma_interleaved_RRGGBB_LE : heif_chroma_interleaved_RGB,
                          opts);
  heif_decoding_options_free(opts);
  ImgPtr img(raw_img);
  if (err.code != heif_error_Ok) return std::string("HEIF decode: ") + err.message;

  const int w = heif_image_get_width(img.get(), heif_channel_interleaved);
  const int h = heif_image_get_height(img.get(), heif_channel_interleaved);
  int stride = 0;
  const uint8_t* plane = heif_image_get_plane_readonly(img.get(), heif_channel_interleaved, &stride);
  if (!plane || w <= 0 || h <= 0) return "HEIF: no image data";

  image->Allocate(uint32_t(w), uint32_t(h), 3, high ? 2 : 1);
  if (!high) {
    for (int y = 0; y < h; ++y) {
      std::memcpy(image->row(uint32_t(y)), plane + size_t(y) * size_t(stride), image->row_bytes());
    }
  } else {
    const int shift = 16 - info->bit_depth;
    for (int y = 0; y < h; ++y) {
      const uint8_t* s = plane + size_t(y) * size_t(stride);
      uint16_t* d = reinterpret_cast<uint16_t*>(image->row(uint32_t(y)));
      for (int i = 0; i < w * 3; ++i) {
        const uint32_t v = uint32_t(s[2 * i]) | uint32_t(s[2 * i + 1]) << 8;  // LE
        // Expand N-bit to 16-bit full range by bit replication.
        d[i] = uint16_t((v << shift) | (v >> (info->bit_depth - shift > 0 ? info->bit_depth - shift : 0)));
      }
    }
  }
  // Pixels are upright now: EXIF orientation must not be applied again.
  meta->orientation = 1;
  if (!meta->exif.empty()) ExifSetOrientation(meta->exif, 1);
  return "";
}

}  // namespace dl
