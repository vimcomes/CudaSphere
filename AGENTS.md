# CudaSphere — AGENTS.md

## Project Overview
CudaSphere is a real-time 3D viewer featuring a rotating textured sphere with interactive lighting, shadows, and CUDA-accelerated image processing.

Rendered objects: sphere (main), ground plane, light marker.
Controls: LMB drag = move light, RMB drag = orbit camera, Scroll = zoom.

## Branch Structure
- `main` — stable, reviewed
- `develop.featured` — ground plane, shadow, ImGui controls, wireframe, bg color
- `cuda` — all CUDA features (procedural texture, image effects, benchmark)

## Tech Stack
- **Language**: C++20, CUDA 13.0
- **Graphics**: OpenGL 3.3 Core Profile
- **Windowing**: SDL2
- **Math**: GLM
- **UI**: ImGui (downloaded via FetchContent)
- **Image loading**: stb_image (single-header, downloaded in repo)

## Key Files

| File | Purpose |
|------|---------|
| `src/main.cpp` | Application entry, game loop, ImGui panel, event handling |
| `src/shader.cpp` | `Shader` class: compile, link, uniform cache |
| `src/sphere_mesh.cpp` | UV-sphere generation (Vertex, SphereMesh) |
| `src/texture_loader.cpp` | CUDA-OpenGL interop, PBO, image resize/upload |
| `src/camera.cpp` | Orbital camera (yaw/pitch/distance) |
| `src/input_manager.cpp` | SDL event dispatch, key/scroll/drop callbacks |
| `cuda/kernel.cu` | CUDA kernel: procedural plasma + image effects |
| `shaders/sphere.frag` | Blinn-Phong lighting, gamma via GL_FRAMEBUFFER_SRGB |
| `shaders/shadow.frag` | Ray-traced shadow receiver (sphere occlusion) |
| `shaders/ground.frag` | Checkerboard ground plane |
| `shaders/marker.frag` | Light position marker (smooth circle) |
| `CMakeLists.txt` | Build: target_link_libraries, CUDA arch option |

## Architecture Notes

### CUDA-OpenGL Interop
- **PBO** (pixel buffer object) is the bridge: GL creates PBO, CUDA registers it via `cudaGraphicsGLRegisterBuffer`
- Each frame: `map → get pointer → launch kernel → unmap → glTexSubImage2D`
- `cudaDeviceSynchronize()` after kernel, before unmap
- Texture format: `GL_SRGB8_ALPHA8` (hardware sRGB→linear on read)
  - CUDA procedural output is gamma-encoded (`pow(x, 1/2.2)`) before writing
  - Loaded image pixels are already sRGB → no encoding needed

### Shader Pipeline
1. Ground plane (opaque, depth writes)
2. Shadow on ground (blended, no depth test)
3. Sphere (alpha blending if `uAlpha < 1.0`)
4. Wireframe overlay (if enabled, overrides alpha to 1.0)
5. Light marker (no depth test, always on top)
6. ImGui overlay

### Rendering Conventions
- `glEnable(GL_FRAMEBUFFER_SRGB)` — hardware gamma on output
- Sphere uses Blinn-Phong: ambient + diffuse + specular, tone-mapped
- Camera position is passed as `uCamPos` uniform for correct view vector

## Build

```bash
# CUDA build (default)
cmake -B cmake-build-cuda -DCMAKE_BUILD_TYPE=Release
cmake --build cmake-build-cuda -j$(nproc)
./cmake-build-cuda/cuda_sphere

# Non-CUDA build
cmake -B cmake-build-nocuda -DCMAKE_BUILD_TYPE=Release -DCUDA_ENABLED=OFF
cmake --build cmake-build-nocuda -j$(nproc)
./cmake-build-nocuda/cuda_sphere texture.png
```

## CUDA Options
- `-DCUDA_ENABLED=ON/OFF` (default ON)
- `-DCUDA_ARCH=89` — compute capability (default 89 for RTX 4070 Ti SUPER)

## Known Limitations
- `checkCuda()` calls `abort()` on error (no graceful shutdown)
- Benchmark uses FPS averaging over 5 seconds, accuracy ±10%
- InputManager uses global `stbi_set_flip_vertically_on_load` state
