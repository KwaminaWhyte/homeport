/* Picture files, read and written by the Mac. */
#ifndef KIT_GDIPLUS_FILES_H
#define KIT_GDIPLUS_FILES_H

#include <cstddef>
#include <cstdint>
#include <vector>

struct FilePicture {
    uint32_t width = 0, height = 0;
    bool clear = false;            /* it has an alpha channel */
    std::vector<uint8_t> pixels;   /* blue, green, red, alpha, from the top, colours not multiplied by alpha */
};
enum class FileKind { png, jpeg, bmp, gif, tiff };

bool kit_picture_read(const void *file, size_t bytes, FilePicture &out);
bool kit_picture_write(const FilePicture &picture, FileKind kind, double quality, std::vector<uint8_t> &file); /* quality 0 to 1, below 0 for the usual one */

#endif
