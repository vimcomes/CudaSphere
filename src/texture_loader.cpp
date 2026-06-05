// IMPORTANT: GL/glew.h must be included before any GL-related headers
#include <GL/glew.h>
#include "cuda_utils.hpp"
#include "texture_loader.hpp"

#include <cuda_gl_interop.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <png.h>
#include <string>

HostImage make_checker_fallback(int width, int height) {
    HostImage img;
    img.width = width;
    img.height = height;
    img.channels = 4;
    img.pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const bool checker = ((x / 32) + (y / 32)) % 2 == 0;
            const unsigned char c = checker ? 220 : 60;
            const unsigned char r = static_cast<unsigned char>((static_cast<float>(x) / width) * 255.0f);
            const unsigned char g = static_cast<unsigned char>((static_cast<float>(y) / height) * 255.0f);
            const size_t idx = (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4;
            img.pixels[idx + 0] = static_cast<unsigned char>((c + r) / 2);
            img.pixels[idx + 1] = static_cast<unsigned char>((c + g) / 2);
            img.pixels[idx + 2] = c;
            img.pixels[idx + 3] = 255;
        }
    }
    return img;
}

static bool load_ppm(const std::string& path, HostImage& img) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }

    auto read_next_int = [&](int& out) -> bool {
        std::string token;
        while (file >> token) {
            if (!token.empty() && token[0] == '#') {
                file.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                continue;
            }
            out = std::stoi(token);
            return true;
        }
        return false;
    };

    std::string magic;
    file >> magic;
    if (magic != "P6") {
        return false;
    }

    int w = 0, h = 0, maxVal = 0;
    if (!read_next_int(w) || !read_next_int(h) || !read_next_int(maxVal)) {
        return false;
    }
    file.get();

    if (w <= 0 || h <= 0 || maxVal <= 0 || maxVal > 255) {
        return false;
    }

    std::vector<unsigned char> rgb(static_cast<size_t>(w) * static_cast<size_t>(h) * 3);
    file.read(reinterpret_cast<char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
    if (!file) {
        return false;
    }

    img.width = w;
    img.height = h;
    img.channels = 4;
    img.pixels.resize(static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
    for (int i = 0; i < w * h; ++i) {
        img.pixels[i * 4 + 0] = rgb[i * 3 + 0];
        img.pixels[i * 4 + 1] = rgb[i * 3 + 1];
        img.pixels[i * 4 + 2] = rgb[i * 3 + 2];
        img.pixels[i * 4 + 3] = 255;
    }
    return true;
}

HostImage load_image_rgba(const std::string& path) {
    HostImage img;
    auto load_png = [&](const std::string& filename, HostImage& out) -> bool {
        FILE* fp = fopen(filename.c_str(), "rb");
        if (!fp) return false;

        png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
        if (!png_ptr) { fclose(fp); return false; }
        png_infop info_ptr = png_create_info_struct(png_ptr);
        if (!info_ptr) { png_destroy_read_struct(&png_ptr, nullptr, nullptr); fclose(fp); return false; }
        if (setjmp(png_jmpbuf(png_ptr))) {
            png_destroy_read_struct(&png_ptr, &info_ptr, nullptr);
            fclose(fp);
            return false;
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

        png_set_filler(png_ptr, 0xFF, PNG_FILLER_AFTER);
        png_set_gray_to_rgb(png_ptr);

        png_read_update_info(png_ptr, info_ptr);

        out.width = static_cast<int>(w);
        out.height = static_cast<int>(h);
        out.channels = 4;
        out.pixels.resize(static_cast<size_t>(out.width) * static_cast<size_t>(out.height) * 4);

        std::vector<png_bytep> row_pointers(out.height);
        for (int y = 0; y < out.height; ++y) {
            row_pointers[y] = reinterpret_cast<png_bytep>(out.pixels.data() + static_cast<size_t>(y) * out.width * 4);
        }

        png_read_image(png_ptr, row_pointers.data());
        png_destroy_read_struct(&png_ptr, &info_ptr, nullptr);
        fclose(fp);
        return true;
    };

    if (load_png(path, img)) {
        return img;
    }

    if (!load_ppm(path, img)) {
        std::cerr << "Failed to load image: " << path << std::endl;
    }
    return img;
}

CudaTexture create_cuda_texture(const HostImage& img) {
    CudaTexture tex{};
    if (!img.valid()) {
        return tex;
    }

    const cudaChannelFormatDesc channelDesc = cudaCreateChannelDesc<uchar4>();
    checkCuda(cudaMallocArray(&tex.array, &channelDesc, img.width, img.height), "cudaMallocArray failed");

    const size_t pitch = static_cast<size_t>(img.width) * sizeof(uchar4);
    checkCuda(cudaMemcpy2DToArray(tex.array,
                                   0, 0,
                                   img.pixels.data(),
                                   pitch,
                                   pitch,
                                   img.height,
                                   cudaMemcpyHostToDevice),
              "cudaMemcpy2DToArray failed");

    cudaResourceDesc resDesc{};
    resDesc.resType = cudaResourceTypeArray;
    resDesc.res.array.array = tex.array;

    cudaTextureDesc texDesc{};
    texDesc.addressMode[0] = cudaAddressModeWrap;
    texDesc.addressMode[1] = cudaAddressModeWrap;
    texDesc.filterMode = cudaFilterModeLinear;
    texDesc.readMode = cudaReadModeNormalizedFloat;
    texDesc.normalizedCoords = 1;

    checkCuda(cudaCreateTextureObject(&tex.object, &resDesc, &texDesc, nullptr), "cudaCreateTextureObject failed");
    return tex;
}

void destroy_cuda_texture(CudaTexture& tex) {
    if (tex.object) {
        cudaDestroyTextureObject(tex.object);
        tex.object = 0;
    }
    if (tex.array) {
        cudaFreeArray(tex.array);
        tex.array = nullptr;
    }
}

extern "C" void launch_generate_texture(uchar4* d_pixels, const uchar4* d_input,
                                        int w, int h, float time, int effect, float intensity,
                                        float hasInput);

static void resize_bilinear(const unsigned char* src, int sw, int sh,
                            unsigned char* dst, int dw, int dh) {
    for (int y = 0; y < dh; ++y) {
        for (int x = 0; x < dw; ++x) {
            float sx = (static_cast<float>(x) + 0.5f) * sw / dw - 0.5f;
            float sy = (static_cast<float>(y) + 0.5f) * sh / dh - 0.5f;
            int ix = static_cast<int>(floorf(sx));
            int iy = static_cast<int>(floorf(sy));
            float fx = sx - ix, fy = sy - iy;
            ix = std::max(0, std::min(sw - 2, ix));
            iy = std::max(0, std::min(sh - 2, iy));
            for (int c = 0; c < 4; ++c) {
                float v = (1 - fx) * (1 - fy) * src[(iy * sw + ix) * 4 + c]
                        + fx * (1 - fy) * src[(iy * sw + (ix + 1)) * 4 + c]
                        + (1 - fx) * fy * src[((iy + 1) * sw + ix) * 4 + c]
                        + fx * fy * src[((iy + 1) * sw + (ix + 1)) * 4 + c];
                dst[(y * dw + x) * 4 + c] = static_cast<unsigned char>(v);
            }
        }
    }
}

CudaInteropTexture create_interop_texture(int width, int height) {
    CudaInteropTexture tex;
    tex.width = width;
    tex.height = height;

    glGenTextures(1, &tex.glTex);
    glBindTexture(GL_TEXTURE_2D, tex.glTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glGenBuffers(1, &tex.pbo);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, tex.pbo);
    glBufferData(GL_PIXEL_UNPACK_BUFFER, static_cast<GLsizeiptr>(width) * height * 4, nullptr, GL_DYNAMIC_DRAW);

    cudaGraphicsResource_t cudaRes = nullptr;
    checkCuda(cudaGraphicsGLRegisterBuffer(&cudaRes, tex.pbo, cudaGraphicsMapFlagsWriteDiscard),
              "cudaGraphicsGLRegisterBuffer failed");
    tex.cudaRes = cudaRes;

    checkCuda(cudaGraphicsMapResources(1, &cudaRes, 0), "cudaGraphicsMapResources failed");
    size_t numBytes;
    uchar4* d_pixels = nullptr;
    checkCuda(cudaGraphicsResourceGetMappedPointer(reinterpret_cast<void**>(&d_pixels), &numBytes, cudaRes),
              "cudaGraphicsResourceGetMappedPointer failed");
    tex.d_pixels = d_pixels;

    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    return tex;
}

void destroy_interop_texture(CudaInteropTexture& tex) {
    auto cudaRes = static_cast<cudaGraphicsResource_t>(tex.cudaRes);
    if (cudaRes) {
        cudaGraphicsUnmapResources(1, &cudaRes, 0);
        cudaGraphicsUnregisterResource(cudaRes);
        tex.cudaRes = nullptr;
        tex.d_pixels = nullptr;
    }
    if (tex.d_inputImage) {
        cudaFree(tex.d_inputImage);
        tex.d_inputImage = nullptr;
    }
    if (tex.pbo) {
        glDeleteBuffers(1, &tex.pbo);
        tex.pbo = 0;
    }
    if (tex.glTex) {
        glDeleteTextures(1, &tex.glTex);
        tex.glTex = 0;
    }
}

void update_interop_texture(CudaInteropTexture& tex, float time, int effect, float intensity, bool hasInput) {
    auto d_pixels = static_cast<uchar4*>(tex.d_pixels);
    auto d_input = static_cast<uchar4*>(tex.d_inputImage);
    launch_generate_texture(d_pixels, d_input, tex.width, tex.height, time, effect, intensity, hasInput ? 1.0f : 0.0f);

    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, tex.pbo);
    glBindTexture(GL_TEXTURE_2D, tex.glTex);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, tex.width, tex.height, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
}

void upload_input_image(CudaInteropTexture& tex, const unsigned char* rgba, int imgW, int imgH) {
    if (!tex.d_inputImage)
        checkCuda(cudaMalloc(&tex.d_inputImage,
                   static_cast<size_t>(tex.width) * tex.height * 4),
                  "cudaMalloc input image failed");

    std::vector<unsigned char> resized(static_cast<size_t>(tex.width) * tex.height * 4);
    resize_bilinear(rgba, imgW, imgH, resized.data(), tex.width, tex.height);

    checkCuda(cudaMemcpy(tex.d_inputImage, resized.data(),
               static_cast<size_t>(tex.width) * tex.height * 4,
               cudaMemcpyHostToDevice),
              "cudaMemcpy input image failed");
}

void clear_input_image(CudaInteropTexture& tex) {
    if (tex.d_inputImage) {
        cudaFree(tex.d_inputImage);
        tex.d_inputImage = nullptr;
    }
}
