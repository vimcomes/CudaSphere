<picture>
  <source media="(prefers-color-scheme: dark)" srcset="1.png">
  <img src="1.png" alt="CudaSphere Screenshot" width="100%">
</picture>

<p align="center">
  <h1 align="center">CudaSphere</h1>
  <p align="center">Real-time 3D viewer with CUDA-accelerated GPU image processing</p>
  <p align="center">
    <img src="https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus">
    <img src="https://img.shields.io/badge/CUDA-13.0-76B900?logo=nvidia">
    <img src="https://img.shields.io/badge/OpenGL-3.3%20Core-5586A4?logo=opengl">
    <img src="https://img.shields.io/badge/SDL2-5B5B5B?logo=sdl">
    <img src="https://img.shields.io/badge/license-MIT-blue">
  </p>
</p>

---

## Overview

**CudaSphere** is an interactive 3D application that renders a rotating UV-sphere with Blinn-Phong lighting, a checkerboard ground plane, and ray-traced soft shadows. It leverages **CUDA** for procedural texture generation and real-time image effects, with a fallback non-CUDA mode for systems without an NVIDIA GPU.

Drop any image onto the window to apply GPU-accelerated effects — Grayscale, Sepia, Invert, Pixelate, or Wave — and benchmark the performance difference.

## Features

- **3D Sphere** with UV mapping, Blinn-Phong lighting, and smooth rotation
- **Interactive Light** — drag LMB to reposition the light source in real time
- **Orbital Camera** — drag RMB to orbit, scroll to zoom, with a dedicated `Camera` class
- **Procedural CUDA Texture** — animated plasma pattern generated at 1024×1024 on the GPU
- **CUDA Image Effects** — drop any image to apply Grayscale / Sepia / Invert / Pixelate / Wave via GPU kernel
- **CUDA ON / OFF Toggle** — compare CPU vs GPU rendering paths instantly
- **Checkerboard Ground Plane** — with perspective-correct tiling
- **Ray-Traced Soft Shadow** — sphere occlusion computed per fragment on the ground
- **Wireframe Overlay** — toggle with <kbd>W</kbd>
- **ImGui Control Panel** — real-time tweaking of light, shadow, material, and background
- **FPS Benchmark** — measures average FPS over 5 seconds for CUDA ON vs OFF

## Controls

| Input | Action |
|-------|--------|
| LMB drag | Move light source |
| LMB drag (on ImGui) | Adjust sliders |
| RMB drag | Orbit camera |
| Scroll | Zoom in / out |
| <kbd>G</kbd> | Toggle ground plane |
| <kbd>W</kbd> | Toggle wireframe overlay |
| <kbd>S</kbd> | Toggle shadow |
| Drop image file | Load into CUDA effect pipeline |
| <kbd>Esc</kbd> | Exit |

## Build

### Requirements

- CMake ≥ 3.18
- C++20 compiler (GCC 11+, Clang 14+, MSVC 2022)
- SDL2, GLEW, GLM development libraries
- CUDA 12+ (optional — build without with `-DCUDA_ENABLED=OFF`)

### CUDA build (default)

```bash
cmake -B cmake-build-cuda -DCMAKE_BUILD_TYPE=Release
cmake --build cmake-build-cuda -j$(nproc)
./cmake-build-cuda/cuda_sphere
```

### Non-CUDA build

```bash
cmake -B cmake-build-nocuda -DCMAKE_BUILD_TYPE=Release -DCUDA_ENABLED=OFF
cmake --build cmake-build-nocuda -j$(nproc)
./cmake-build-nocuda/cuda_sphere texture.png
```

### Custom CUDA architecture

```bash
cmake -B cmake-build-cuda -DCUDA_ARCH=86    # RTX 30xx series
cmake -B cmake-build-cuda -DCUDA_ARCH=89    # RTX 40xx series (default)
```

## Project Structure

```
├── CMakeLists.txt              # Build configuration
├── cuda/
│   └── kernel.cu               # CUDA kernel: procedural plasma + image effects
├── shaders/
│   ├── sphere.vert / .frag     # Blinn-Phong lighting with gamma correction
│   ├── shadow.vert / .frag     # Ray-traced soft shadow receiver
│   ├── ground.vert / .frag     # Checkerboard ground plane
│   └── marker.vert / .frag     # Light position marker (smooth circle)
├── src/
│   ├── main.cpp                # Application entry point, game loop, ImGui panel
│   ├── shader.cpp              # Shader compilation, linking, uniform cache
│   ├── sphere_mesh.cpp         # UV-sphere mesh generation
│   ├── camera.cpp              # Orbital camera (yaw / pitch / distance)
│   ├── input_manager.cpp       # SDL event dispatch, callbacks
│   ├── texture_loader.cpp      # CUDA-OpenGL interop via PBO
│   └── stb_image.cpp           # Image loading (stb_image)
└── include/
    ├── shader.hpp
    ├── sphere_mesh.hpp
    ├── camera.hpp
    ├── input_manager.hpp
    ├── texture_loader.hpp
    ├── cuda_utils.hpp
    └── stb_image.h
```

## Architecture

### CUDA-OpenGL Interop

The texture pipeline uses a **PBO** (Pixel Buffer Object) as the bridge between OpenGL and CUDA. Each frame:

1. Map the PBO via `cudaGraphicsGLRegisterBuffer`
2. Get a device pointer with `cudaGraphicsResourceGetMappedPointer`
3. Launch the CUDA kernel (procedural plasma or image effect)
4. Synchronize with `cudaDeviceSynchronize()`
5. Unmap and upload to OpenGL with `glTexSubImage2D`

### Rendering Pipeline

1. **Ground plane** — opaque, writes depth
2. **Shadow** — blended over ground, skips depth test
3. **Sphere** — alpha-blended if opacity < 1.0
4. **Wireframe** — overrides alpha to 1.0 when enabled
5. **Light marker** — always on top, no depth test
6. **ImGui overlay** — debug / control panel

## License

MIT
