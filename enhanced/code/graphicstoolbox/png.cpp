// P0173: the pictures of other players' custom maps, read by today's libpng (enhanced/external/libpng) instead of the game's
// of 2007. The game's own is left for writing its screenshots.
#include "code/core/containers/string.h"
#include "code/core/containers/vector.h"
#include "code/core/mem/memmng.h"
#include "code/graphicstoolbox/datablob.h"
#include "external/gear/container/pair.h"
#include "runtime/enhanced.h"
#include "runtime/jump.h"
#include "external/libpng/names.h"
#include "external/libpng/png.h"

struct SImageInfo {
    unsigned char* m_imageData;
    unsigned int m_width, m_height, m_numChannels, m_bitDepth, m_stride;
    ndVector<Gear::SacPair<ndStringBase<char>, ndStringBase<char>>> m_metaData;  // key, text
};
FC4_SIZE(SImageInfo, 0x30);

namespace {
// The largest picture. Those who call multiply width, height, channels and bits in 32 bits, which these can't overflow.
const unsigned int kLargest = 8192;
const unsigned int kMostTexts = 64, kLongestText = 1 << 16;

struct Reading {
    const unsigned char* data;
    uint64 left;
    JumpState failed;
};

void Read(png_structp png, png_bytep out, size_t size) {
    Reading& r = *(Reading*)png_get_io_ptr(png);
    if (size > r.left)
        png_error(png, "it ends early");
    __builtin_memcpy(out, r.data, size);
    r.data += size;
    r.left -= size;
}
void Failed(png_structp png, png_const_charp) {
    FC4_LONGJUMP(((Reading*)png_get_error_ptr(png))->failed);
}
void Ignore(png_structp, png_const_charp) {}

// All that is made along the way, where a failure finds it.
struct Made {
    png_structp png;
    png_infop info;
    unsigned char* pixels;
    unsigned char** rows;
};

__attribute__((noinline)) bool Decode(SImageInfo& image, Reading& reading, Made& made, bool rgb, bool pixels) {
    if (FC4_SETJUMP(reading.failed))
        return false;
    made.png = png_create_read_struct(PNG_LIBPNG_VER_STRING, &reading, Failed, Ignore);
    if (!made.png || !(made.info = png_create_info_struct(made.png)))
        return false;
    png_set_read_fn(made.png, &reading, Read);
    png_set_user_limits(made.png, kLargest, kLargest);
    png_set_chunk_cache_max(made.png, kMostTexts);
    png_set_chunk_malloc_max(made.png, kLongestText);
    png_read_info(made.png, made.info);
    const int color = png_get_color_type(made.png, made.info);
    if (color == PNG_COLOR_TYPE_PALETTE || color == PNG_COLOR_TYPE_GRAY_ALPHA || png_get_bit_depth(made.png, made.info) != 8)
        return false;  // as the original

    const unsigned int width = png_get_image_width(made.png, made.info), height = png_get_image_height(made.png, made.info);
    const unsigned int channels = png_get_channels(made.png, made.info);
    if (pixels) {
        if (!rgb)
            png_set_bgr(made.png);
        const unsigned int stride = width * channels;
        if (png_get_rowbytes(made.png, made.info) != stride)
            return false;
        made.pixels = (unsigned char*)CMemMng::NMalloc(stride * height, 0);
        made.rows = (unsigned char**)CMemMng::NMalloc(height * sizeof(void*), 0);
        if (!made.pixels || !made.rows)
            return false;
        for (unsigned int y = 0; y < height; ++y)
            made.rows[y] = made.pixels + (uint64)stride * y;
        png_read_image(made.png, made.rows);
    }
    image.m_width = width;
    image.m_height = height;
    image.m_numChannels = channels;
    image.m_bitDepth = 8;
    return true;
}

__attribute__((noinline)) void AddTexts(SImageInfo& image, const Made& made) {
    png_textp texts;
    int count = 0;
    png_get_text(made.png, made.info, &texts, &count);
    for (int i = 0; i < count; ++i) {
        ndStringBase<char> key(texts[i].key), text(texts[i].text);
        image.m_metaData.InlinePushBack(Gear::SacPair<ndStringBase<char>, ndStringBase<char>>(key, text));
    }
}
}  // namespace

// 180171DD0. The caller frees the picture. The game's LoadPngData isn't called any more.
bool LoadPngFromFileInMemory(SImageInfo& image, const CDataBlob& file, bool rgb, bool pixels) {
    Reading reading;
    reading.data = (const unsigned char*)file.m_data;
    reading.left = file.m_data ? file.m_size : 0;
    Made made = {};
    const bool good = Decode(image, reading, made, rgb, pixels);
    if (good)
        AddTexts(image, made);
    if (made.rows)
        CMemMng::NFree(made.rows);
    if (good)
        image.m_imageData = made.pixels;  // null without `pixels`
    else if (made.pixels)
        CMemMng::NFree(made.pixels);
    if (made.png)
        png_destroy_read_struct(&made.png, &made.info, nullptr);
    return good;
}
