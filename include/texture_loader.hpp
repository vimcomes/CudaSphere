#pragma once

#include <cuda_runtime.h>

#include <string>
#include <vector>

struct HostImage {
    int width = 0;
    int height = 0;
    int channels = 0;
    std::vector<unsigned char> pixels;
    bool valid() const { return width > 0 && height > 0 && !pixels.empty(); }
};

struct CudaTexture {
    cudaArray_t array = nullptr;
    cudaTextureObject_t object = 0;
};

struct CudaInteropTexture {
    unsigned int glTex = 0;
    unsigned int pbo = 0;
    void* cudaRes = nullptr;
    void* d_pixels = nullptr;
    int width = 0;
    int height = 0;
};

HostImage load_image_rgba(const std::string& path);
HostImage make_checker_fallback(int width = 256, int height = 256);

CudaTexture create_cuda_texture(const HostImage& img);
void destroy_cuda_texture(CudaTexture& tex);

CudaInteropTexture create_interop_texture(int width, int height);
void destroy_interop_texture(CudaInteropTexture& tex);
void update_interop_texture(CudaInteropTexture& tex, float time);
