# CudaSphere

Real-time 3D viewer with a rotating textured sphere, interactive lighting, shadow, and CUDA-accelerated image processing.

## Features

- **3D sphere** with Blinn-Phong lighting, texture, rotation
- **Interactive light** — drag LMB to move the light source
- **Orbital camera** — drag RMB to orbit, Scroll to zoom
- **Procedural CUDA texture** — animated plasma pattern generated on GPU (1024×1024)
- **CUDA image effects** — drop any image onto the window, apply Grayscale/Sepia/Invert/Pixelate/Wave on GPU
- **CUDA ON/OFF toggle** — compare performance with and without GPU processing
- **Ground plane** with checkerboard pattern
- **Soft shadow** — ray-traced sphere occlusion on the ground
- **Wireframe overlay** — toggle with W
- **ImGui control panel** — all parameters adjustable in real-time
- **Benchmark** — measure FPS with CUDA ON vs OFF over 5 seconds

## Controls

| Input | Action |
|-------|--------|
| LMB drag | Move light source |
| LMB drag (on ImGui) | Adjust sliders |
| RMB drag | Orbit camera |
| Scroll | Zoom in/out |
| G | Toggle ground plane |
| W | Toggle wireframe |
| S | Toggle shadow |
| Drop image | Load image into CUDA processing |
| Esc | Exit |

## Build

### Requirements
- CMake ≥ 3.18
- C++20 compiler
- SDL2, GLEW, GLM development libraries
- CUDA 12+ (optional, for CUDA features)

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
cmake -B cmake-build-cuda -DCUDA_ARCH=86    # e.g. for RTX 30xx
```

## Project Structure
```
├── CMakeLists.txt
├── cuda/
│   └── kernel.cu          # CUDA kernel: procedural + effects
├── shaders/
│   ├── sphere.vert/frag   # Sphere Blinn-Phong shader
│   ├── shadow.vert/frag   # Ray-traced shadow receiver
│   ├── ground.vert/frag   # Checkerboard ground plane
│   └── marker.vert/frag   # Light marker
├── src/
│   ├── main.cpp           # Application entry + game loop
│   ├── shader.cpp         # Shader compilation + uniform cache
│   ├── sphere_mesh.cpp    # UV-sphere mesh generation
│   ├── camera.cpp         # Orbital camera
│   ├── input_manager.cpp  # SDL event processing
│   ├── texture_loader.cpp # CUDA-OpenGL interop (PBO)
│   └── stb_image.cpp      # Image loading (PNG, JPEG, BMP, GIF, ...)
└── include/
    ├── shader.hpp
    ├── sphere_mesh.hpp
    ├── camera.hpp
    ├── input_manager.hpp
    ├── texture_loader.hpp
    ├── cuda_utils.hpp
    └── stb_image.h
```
