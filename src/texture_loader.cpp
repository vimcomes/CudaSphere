// IMPORTANT: GL/glew.h must be included before any GL-related headers
#include <GL/glew.h>
#include "cuda_utils.hpp"
#include "texture_loader.hpp"

#include <cuda_gl_interop.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>

#include "stb_image.h"

HostImage load_image_rgba(const std::string& path) {
    HostImage img;
    int w, h, n;
    stbi_set_flip_vertically_on_load(1);
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &n, 4);
    if (data) {
        img.width = w;
        img.height = h;
        img.channels = 4;
        img.pixels.assign(data, data + static_cast<size_t>(w) * h * 4);
        stbi_image_free(data);
    } else {
        std::cerr << "Failed to load image: " << path << " (" << stbi_failure_reason() << ")" << std::endl;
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
            if (sw < 2 || sh < 2) {
                dst[(y * dw + x) * 4 + 0] = src[0];
                dst[(y * dw + x) * 4 + 1] = src[1];
                dst[(y * dw + x) * 4 + 2] = src[2];
                dst[(y * dw + x) * 4 + 3] = src[3];
                continue;
            }
            ix = std::clamp(ix, 0, sw - 2);
            iy = std::clamp(iy, 0, sh - 2);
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
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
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

    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    return tex;
}

void destroy_interop_texture(CudaInteropTexture& tex) {
    auto cudaRes = static_cast<cudaGraphicsResource_t>(tex.cudaRes);
    if (cudaRes) {
        cudaGraphicsUnregisterResource(cudaRes);
        tex.cudaRes = nullptr;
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
    auto cudaRes = static_cast<cudaGraphicsResource_t>(tex.cudaRes);

    cudaEvent_t startEv, stopEv;
    checkCuda(cudaEventCreate(&startEv), "cudaEventCreate failed");
    checkCuda(cudaEventCreate(&stopEv), "cudaEventCreate failed");
    cudaEventRecord(startEv, 0);

    checkCuda(cudaGraphicsMapResources(1, &cudaRes, 0), "cudaGraphicsMapResources failed");
    size_t numBytes;
    uchar4* d_pixels = nullptr;
    checkCuda(cudaGraphicsResourceGetMappedPointer(reinterpret_cast<void**>(&d_pixels), &numBytes, cudaRes),
              "cudaGraphicsResourceGetMappedPointer failed");

    auto d_input = static_cast<uchar4*>(tex.d_inputImage);
    launch_generate_texture(d_pixels, d_input, tex.width, tex.height, time, effect, intensity, hasInput ? 1.0f : 0.0f);

    cudaEventRecord(stopEv, 0);
    checkCuda(cudaGraphicsUnmapResources(1, &cudaRes, 0), "cudaGraphicsUnmapResources failed");
    checkCuda(cudaDeviceSynchronize(), "cudaDeviceSynchronize failed");
    float ms;
    cudaEventElapsedTime(&ms, startEv, stopEv);
    tex.lastKernelTimeMs = ms;
    cudaEventDestroy(startEv);
    cudaEventDestroy(stopEv);

    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, tex.pbo);
    glBindTexture(GL_TEXTURE_2D, tex.glTex);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, tex.width, tex.height, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
}

void resize_interop_texture(CudaInteropTexture& tex, int newWidth, int newHeight) {
    if (newWidth == tex.width && newHeight == tex.height) return;

    bool hadInput = tex.d_inputImage != nullptr;
    std::vector<unsigned char> savedInput;
    if (hadInput) {
        savedInput.resize(static_cast<size_t>(tex.width) * tex.height * 4);
        checkCuda(cudaMemcpy(savedInput.data(), tex.d_inputImage, savedInput.size(), cudaMemcpyDeviceToHost),
                  "cudaMemcpy in resize failed");
    }

    int oldW = tex.width, oldH = tex.height;
    destroy_interop_texture(tex);
    tex = create_interop_texture(newWidth, newHeight);

    if (hadInput)
        upload_input_image(tex, savedInput.data(), oldW, oldH);
}

void upload_input_image(CudaInteropTexture& tex, const unsigned char* rgba, int imgW, int imgH) {
    if (tex.width <= 0 || tex.height <= 0) return;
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
