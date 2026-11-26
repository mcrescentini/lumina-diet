// Diet Lumina — minimal EXIF (TIFF) and XMP editing.
#ifndef DLUMINA_SRC_EXIF_H_
#define DLUMINA_SRC_EXIF_H_

#include <cstdint>
#include <vector>

namespace dl {

// Reads the orientation tag (0x0112) from IFD0. Returns 1 when absent/invalid.
int ExifGetOrientation(const std::vector<uint8_t>& tiff);

// Rewrites the orientation tag in place. Returns false if the tag is absent.
bool ExifSetOrientation(std::vector<uint8_t>& tiff, int orientation);

// Zeroes every GPS value and empties the GPS IFD. Returns true if GPS data was found.
bool ExifStripGps(std::vector<uint8_t>& tiff);

// Removes exif:GPS* properties (attributes and elements) from an XMP packet.
bool XmpStripGps(std::vector<uint8_t>& xmp);

}  // namespace dl

#endif  // DLUMINA_SRC_EXIF_H_
