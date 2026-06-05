#include "stb_image.h"

#include <png.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <cstring>

// Флаг переворота по вертикали (как в настоящем stb_image)
static bool g_flip = false;

void stbi_set_flip_vertically_on_load(int flag_true_if_should_flip) {
    g_flip = (flag_true_if_should_flip != 0);
}

// Загрузка PNG в RGBA8. Возвращает malloc-нутый буфер (stbi_image_free).
unsigned char* stbi_load(const char* filename, int* x, int* y, int* channels_in_file, int desired_channels) {
    (void)desired_channels;
    FILE* fp = fopen(filename, "rb");
    if (!fp) return nullptr;

    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    if (!png_ptr) { fclose(fp); return nullptr; }
    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr) { png_destroy_read_struct(&png_ptr, nullptr, nullptr); fclose(fp); return nullptr; }
    if (setjmp(png_jmpbuf(png_ptr))) {
        png_destroy_read_struct(&png_ptr, &info_ptr, nullptr);
        fclose(fp);
        return nullptr;
    }

    png_init_io(png_ptr, fp);
    png_read_info(png_ptr, info_ptr);

    png_uint_32 w, h;
    int bit_depth, color_type;
    png_get_IHDR(png_ptr, info_ptr, &w, &h, &bit_depth, &color_type, nullptr, nullptr, nullptr);

    if (bit_depth == 16) png_set_strip_16(png_ptr);
    if (color_type == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png_ptr);
    if (color_type == PNG_COLOR_TYPE_GRAY && bit_depth < 8) png_set_expand_gray_1_2_4_to_8(png_ptr);
    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png_ptr);

    // Ensure RGBA8
    png_set_filler(png_ptr, 0xFF, PNG_FILLER_AFTER);
    png_set_gray_to_rgb(png_ptr);

    png_read_update_info(png_ptr, info_ptr);

    std::vector<unsigned char> buffer(static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
    std::vector<png_bytep> rows(h);
    for (png_uint_32 i = 0; i < h; ++i) {
        png_uint_32 row = g_flip ? (h - 1 - i) : i;
        rows[i] = buffer.data() + row * w * 4;
    }

    png_read_image(png_ptr, rows.data());
    png_destroy_read_struct(&png_ptr, &info_ptr, nullptr);
    fclose(fp);

    if (x) *x = static_cast<int>(w);
    if (y) *y = static_cast<int>(h);
    if (channels_in_file) *channels_in_file = 4;

    unsigned char* out = static_cast<unsigned char*>(std::malloc(buffer.size()));
    if (!out) return nullptr;
    std::memcpy(out, buffer.data(), buffer.size());
    return out;
}

void stbi_image_free(void* retval_from_stbi_load) {
    std::free(retval_from_stbi_load);
}
