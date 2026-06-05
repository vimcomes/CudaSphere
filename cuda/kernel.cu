#include <cuda_runtime.h>
#include <device_launch_parameters.h>

__device__ inline float mix(float a, float b, float t) {
    return a * (1.0f - t) + b * t;
}

__global__ void generate_texture_kernel(uchar4* pixels, const uchar4* inputImg, int w, int h,
                                        float time, int effect, float intensity, float hasInput) {
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;
    if (x >= w || y >= h) return;

    float u = static_cast<float>(x) / w;
    float v = static_cast<float>(y) / h;

    float r, g, b;

    if (hasInput < 0.5f) {
        // === Procedural plasma ===
        float c1 = sinf(u * 10.0f + time) * cosf(v * 10.0f + time * 0.7f);
        float c2 = sinf((u + v + time * 0.3f) * 6.0f);
        float c3 = cosf((u - v + time * 0.5f) * 8.0f + c1 * 2.0f);

        r = c1 * 0.5f + 0.5f;
        g = c2 * 0.5f + 0.5f;
        b = c3 * 0.5f + 0.5f;

        float du = u - 0.5f, dv = v - 0.5f;
        float vig = 1.0f - (du * du + dv * dv) * 0.6f;
        r *= vig; g *= vig; b *= vig;

        // Gamma-encode: texture is GL_SRGB8_ALPHA8, hardware does sRGB->linear on read
        r = powf(r, 1.0f / 2.2f);
        g = powf(g, 1.0f / 2.2f);
        b = powf(b, 1.0f / 2.2f);

    } else {
        // === Input image with CUDA effects ===
        int px = x, py = y;

        // Pixelate
        if (effect == 4) {
            int blockSize = max(1, static_cast<int>(intensity * 32.0f + 1.0f));
            px = (x / blockSize) * blockSize;
            py = (y / blockSize) * blockSize;
        }

        // Wave distortion
        if (effect == 5) {
            float amp = intensity * 8.0f;
            px = x + static_cast<int>(sinf(v * 20.0f + time * 2.0f) * amp);
            py = y + static_cast<int>(cosf(u * 20.0f + time * 1.5f) * amp);
            px = max(0, min(w - 1, px));
            py = max(0, min(h - 1, py));
        }

        uchar4 inp = inputImg[py * w + px];
        r = inp.x / 255.0f;
        g = inp.y / 255.0f;
        b = inp.z / 255.0f;

        // Grayscale
        if (effect == 1) {
            float gray = 0.299f * r + 0.587f * g + 0.114f * b;
            float t = intensity;
            r = mix(gray, r, 1.0f - t);
            g = mix(gray, g, 1.0f - t);
            b = mix(gray, b, 1.0f - t);
        }

        // Sepia
        if (effect == 2) {
            float sr = 0.393f * r + 0.769f * g + 0.189f * b;
            float sg = 0.349f * r + 0.686f * g + 0.168f * b;
            float sb = 0.272f * r + 0.534f * g + 0.131f * b;
            float t = intensity;
            r = mix(sr, r, 1.0f - t);
            g = mix(sg, g, 1.0f - t);
            b = mix(sb, b, 1.0f - t);
        }

        // Invert
        if (effect == 3) {
            float t = intensity;
            r = mix(1.0f - r, r, 1.0f - t);
            g = mix(1.0f - g, g, 1.0f - t);
            b = mix(1.0f - b, b, 1.0f - t);
        }
    }

    pixels[y * w + x] = make_uchar4(
        static_cast<unsigned char>(min(1.0f, r) * 255.0f),
        static_cast<unsigned char>(min(1.0f, g) * 255.0f),
        static_cast<unsigned char>(min(1.0f, b) * 255.0f),
        255
    );
}

extern "C" void launch_generate_texture(uchar4* d_pixels, const uchar4* d_input,
                                        int w, int h, float time, int effect, float intensity,
                                        float hasInput) {
    dim3 block(16, 16);
    dim3 grid((w + block.x - 1) / block.x, (h + block.y - 1) / block.y);
    generate_texture_kernel<<<grid, block>>>(d_pixels, d_input, w, h, time, effect, intensity, hasInput);
}
