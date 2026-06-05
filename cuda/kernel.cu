#include <cuda_runtime.h>
#include <device_launch_parameters.h>

__global__ void generate_texture_kernel(uchar4* pixels, int w, int h, float time) {
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;
    if (x >= w || y >= h) return;

    float u = static_cast<float>(x) / w;
    float v = static_cast<float>(y) / h;

    float c1 = sinf(u * 10.0f + time) * cosf(v * 10.0f + time * 0.7f);
    float c2 = sinf((u + v + time * 0.3f) * 6.0f);
    float c3 = cosf((u - v + time * 0.5f) * 8.0f + c1 * 2.0f);

    float r = c1 * 0.5f + 0.5f;
    float g = c2 * 0.5f + 0.5f;
    float b = c3 * 0.5f + 0.5f;

    // Modulate with a vignette
    float du = u - 0.5f, dv = v - 0.5f;
    float vig = 1.0f - (du * du + dv * dv) * 0.6f;
    r *= vig; g *= vig; b *= vig;

    pixels[y * w + x] = make_uchar4(
        static_cast<unsigned char>(r * 255.0f),
        static_cast<unsigned char>(g * 255.0f),
        static_cast<unsigned char>(b * 255.0f),
        255
    );
}

extern "C" void launch_generate_texture(uchar4* d_pixels, int w, int h, float time) {
    dim3 block(16, 16);
    dim3 grid((w + block.x - 1) / block.x, (h + block.y - 1) / block.y);
    generate_texture_kernel<<<grid, block>>>(d_pixels, w, h, time);
}
