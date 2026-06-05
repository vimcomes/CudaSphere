#pragma once

#include <cuda_runtime.h>

#include <string>
#include <vector>

struct HostImage {
    int width = 0;
    int height = 0;
    int channels = 0;
    std::vector<unsigned char> pixels;  // RGBA8

    bool valid() const { return width > 0 && height > 0 && !pixels.empty(); }
};

struct CudaTexture {
    cudaArray_t array = nullptr;
    cudaTextureObject_t object = 0;
};

HostImage load_image_rgba(const std::string& path);
HostImage make_checker_fallback(int width = 256, int height = 256);

CudaTexture create_cuda_texture(const HostImage& img);
void destroy_cuda_texture(CudaTexture& tex);
