#include <SDL2/SDL.h>
#include <GL/glew.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#ifdef IMGUI_ENABLED
#include <imgui.h>
#include <backends/imgui_impl_sdl2.h>
#include <backends/imgui_impl_opengl3.h>
#endif

#include "camera.hpp"
#include "input_manager.hpp"
#include "shader.hpp"
#include "sphere_mesh.hpp"

#ifndef CUDA_ENABLED
#include "stb_image.h"
#endif

#ifdef CUDA_ENABLED
#include "texture_loader.hpp"
#endif

static std::string read_file(const std::string& path) {
    std::ifstream f(path);
    if (!f) {
        std::cerr << "Failed to read: " << path << std::endl;
        return {};
    }
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}
#ifndef CUDA_ENABLED
static GLuint load_texture(const std::string& path) {
    int w, h, channels;
    stbi_set_flip_vertically_on_load(1);
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &channels, 4);

    int texW, texH;
    std::vector<unsigned char> fallback;
    if (!data) {
        std::cerr << "Failed to load texture: " << path << ", using fallback" << std::endl;
        texW = 64; texH = 64;
        fallback.resize(static_cast<size_t>(texW) * texH * 4);
        for (int y = 0; y < texH; ++y) {
            for (int x = 0; x < texW; ++x) {
                bool check = ((x / 8) + (y / 8)) % 2 == 0;
                unsigned char c = check ? 200 : 80;
                size_t idx = (static_cast<size_t>(y) * texW + x) * 4;
                fallback[idx + 0] = c;
                fallback[idx + 1] = c;
                fallback[idx + 2] = c;
                fallback[idx + 3] = 255;
            }
        }
        data = fallback.data();
        w = texW; h = texH;
    }

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    if (data != fallback.data())
        stbi_image_free(data);
    return tex;
}
#endif

static void check_gl(const char* stage) {
    GLenum err;
    while ((err = glGetError()) != GL_NO_ERROR)
        std::cerr << "GL error [" << stage << "]: 0x" << std::hex << err << std::dec << std::endl;
}

struct Light {
    float ambientStrength = 0.15f;
    float intensity = 1.0f;
    float shininess = 32.0f;
    float yaw = -0.6f;
    float pitch = 0.6f;
    float radius = 2.5f;
    glm::vec3 position{1.5f, 1.5f, 1.5f};
    glm::vec3 ambientColor{1.0f, 1.0f, 1.0f};
    glm::vec3 diffuseColor{1.0f, 1.0f, 1.0f};
    glm::vec3 specularColor{0.5f, 0.5f, 0.5f};

    glm::vec3 calcPosition() const {
        return glm::vec3(
            radius * cosf(pitch) * sinf(yaw),
            radius * sinf(pitch),
            radius * cosf(pitch) * cosf(yaw)
        );
    }
};

int main(int argc, char** argv) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "SDL_Init: " << SDL_GetError() << std::endl;
        return EXIT_FAILURE;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);

    const int width = 1280;
    const int height = 720;
    SDL_Window* window = SDL_CreateWindow("CudaSphere",
                                          SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          width, height,
                                          SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (!window) {
        std::cerr << "SDL_CreateWindow: " << SDL_GetError() << std::endl;
        SDL_Quit();
        return EXIT_FAILURE;
    }

    SDL_GLContext glctx = SDL_GL_CreateContext(window);
    if (!glctx) {
        std::cerr << "SDL_GL_CreateContext: " << SDL_GetError() << std::endl;
        SDL_DestroyWindow(window);
        SDL_Quit();
        return EXIT_FAILURE;
    }
    SDL_GL_SetSwapInterval(1);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cerr << "GLEW init failed" << std::endl;
        SDL_GL_DeleteContext(glctx);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return EXIT_FAILURE;
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
    glEnable(GL_FRAMEBUFFER_SRGB);
    glEnable(GL_PROGRAM_POINT_SIZE);

    // ---------- Scene Setup ----------
    SphereMesh mesh = generate_sphere(32, 64);

    GLuint vao = 0, vbo = 0, ebo = 0;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(Vertex), mesh.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.indices.size() * sizeof(unsigned int), mesh.indices.data(), GL_STATIC_DRAW);

    const GLsizei stride = sizeof(Vertex);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, position)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, normal)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(Vertex, texcoord)));
    glEnableVertexAttribArray(2);

    GLuint texture = 0;

#ifdef CUDA_ENABLED
    int cudaTexSizeLog2 = 10; // 2^10 = 1024
    int cudaTexSize = 1 << cudaTexSizeLog2;
    CudaInteropTexture cudaTex = create_interop_texture(cudaTexSize, cudaTexSize);
    texture = cudaTex.glTex;
    int cudaEffect = 0;
    float cudaIntensity = 1.0f;
    bool cudaEnabled = true;
    bool benchmarkRunning = false;
    int benchmarkFrames = 0;
    float benchmarkFpsSum = 0.0f;
    float benchmarkResult = 0.0f;
    float benchmarkStartTime = 0.0f;
    std::cout << "CUDA procedural texture: " << cudaTexSize << "x" << cudaTexSize << std::endl;
#else
    std::string texturePath = (argc > 1) ? argv[1] : "texture.png";
    texture = load_texture(texturePath);
#endif

    // ---------- Shaders ----------
    std::string sphereVS = read_file("shaders/sphere.vert");
    std::string sphereFS = read_file("shaders/sphere.frag");
    std::string markerVS = read_file("shaders/marker.vert");
    std::string markerFS = read_file("shaders/marker.frag");

    Shader sphereShader;
    Shader markerShader;
    std::string err;
    if (!sphereShader.compile(sphereVS, sphereFS, err) ||
        !markerShader.compile(markerVS, markerFS, err)) {
        std::cerr << "Shader compile failed: " << err << std::endl;
        return EXIT_FAILURE;
    }

    sphereShader.use();
    sphereShader.setInt("uTex", 0);

    // Marker VAO
    GLuint markerVao = 0, markerVbo = 0;
    glGenVertexArrays(1, &markerVao);
    glGenBuffers(1, &markerVbo);
    glBindVertexArray(markerVao);
    glBindBuffer(GL_ARRAY_BUFFER, markerVbo);
    float dummyPos[3] = {0, 0, 0};
    glBufferData(GL_ARRAY_BUFFER, sizeof(dummyPos), dummyPos, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    // ---------- Shadow & Ground Shaders ----------
    std::string shadowVS = read_file("shaders/shadow.vert");
    std::string shadowFS = read_file("shaders/shadow.frag");
    std::string groundVS = read_file("shaders/ground.vert");
    std::string groundFS = read_file("shaders/ground.frag");

    Shader shadowShader;
    Shader groundShader;
    if (!shadowShader.compile(shadowVS, shadowFS, err) ||
        !groundShader.compile(groundVS, groundFS, err)) {
        std::cerr << "Shadow/ground shader compile failed: " << err << std::endl;
        return EXIT_FAILURE;
    }

    // Ground plane VAO (large quad at y = groundY)
    static const float groundVerts[] = {
        -4.0f, -1.3f, -4.0f,
         4.0f, -1.3f, -4.0f,
         4.0f, -1.3f,  4.0f,
        -4.0f, -1.3f,  4.0f
    };
    static const unsigned int groundIndices[] = { 0, 1, 2, 0, 2, 3 };
    GLuint groundVao = 0, groundVbo = 0, groundEbo = 0;
    glGenVertexArrays(1, &groundVao);
    glGenBuffers(1, &groundVbo);
    glGenBuffers(1, &groundEbo);
    glBindVertexArray(groundVao);
    glBindBuffer(GL_ARRAY_BUFFER, groundVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(groundVerts), groundVerts, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, groundEbo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(groundIndices), groundIndices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);

    // ---------- Camera ----------
    Camera camera;

    // ---------- Input ----------
    InputManager input;

    input.bindKey(SDLK_ESCAPE, [&]() { SDL_Event q; q.type = SDL_QUIT; SDL_PushEvent(&q); });
    input.bindScroll([&](float dy) { camera.zoom(-dy * 0.5f); });
    input.bindDropFile([&](const std::string& path) {
        std::cout << "Drop file: " << path << std::endl;
#ifdef CUDA_ENABLED
        HostImage img = load_image_rgba(path);
        if (img.valid()) {
            upload_input_image(cudaTex, img.pixels.data(), img.width, img.height);
            std::cout << "Loaded -> CUDA: " << img.width << "x" << img.height << std::endl;
        } else {
            std::cerr << "Failed to load dropped image" << std::endl;
        }
#else
        GLuint newTex = load_texture(path);
        if (newTex) {
            glDeleteTextures(1, &texture);
            texture = newTex;
        } else {
            std::cerr << "Failed to load dropped image" << std::endl;
        }
#endif
    });

    // ---------- Lighting ----------
    Light light;

    // ---------- Timing ----------
    auto start = std::chrono::steady_clock::now();

#ifdef IMGUI_ENABLED
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplSDL2_InitForOpenGL(window, glctx);
    ImGui_ImplOpenGL3_Init("#version 330 core");
    input.bindEvent([](const SDL_Event& e) { ImGui_ImplSDL2_ProcessEvent(&e); });
#endif

    // ---------- Main Loop ----------
    bool running = true;
    int winW = width, winH = height;
    float rotationSpeed = 1.0f;
    glm::vec3 bgColor(0.05f, 0.07f, 0.1f);
    bool showWireframe = false;
    bool showShadow = true;
    bool showGround = true;
    float groundY = -1.3f;
    float sphereAlpha = 1.0f;
    float shadowIntensity = 1.0f;
    input.bindKey(SDLK_g, [&]() { showGround = !showGround; });
    input.bindKey(SDLK_w, [&]() { showWireframe = !showWireframe; });
    input.bindKey(SDLK_s, [&]() { showShadow = !showShadow; });

    while (running) {
        input.processEvents(running);

        // --- Input state ---
        bool leftDown = input.isMouseDown(SDL_BUTTON_LEFT);
        bool rightDown = input.isMouseDown(SDL_BUTTON_RIGHT);
        int mx = input.mouseX(), my = input.mouseY();
        static int prevMX = mx, prevMY = my;
        int dx = mx - prevMX, dy = my - prevMY;
        prevMX = mx; prevMY = my;

#ifdef IMGUI_ENABLED
        bool imguiCapturesMouse = ImGui::GetIO().WantCaptureMouse;
#else
        bool imguiCapturesMouse = false;
#endif

        if (leftDown && !rightDown && !imguiCapturesMouse) {
            light.yaw += static_cast<float>(dx) * 0.01f;
            light.pitch += static_cast<float>(dy) * 0.01f;
            light.pitch = glm::clamp(light.pitch, -1.4f, 1.4f);
        }
        if (rightDown && !imguiCapturesMouse) {
            camera.orbit(static_cast<float>(dx) * 0.005f, static_cast<float>(dy) * 0.005f);
        }

        // Resize handling
        int newW, newH;
        SDL_GetWindowSize(window, &newW, &newH);
        if (newW != winW || newH != winH) {
            winW = newW;
            winH = newH;
            glViewport(0, 0, winW, winH);
        }

        // --- Time ---
        auto now = std::chrono::steady_clock::now();
        float elapsed = std::chrono::duration<float>(now - start).count();

        // --- Light ---
        light.position = light.calcPosition();

        // --- Matrices ---
        float aspect = static_cast<float>(winW) / static_cast<float>(winH);
        glm::mat4 proj = camera.projectionMatrix(glm::radians(45.0f), aspect, 0.1f, 100.0f);
        glm::mat4 view = camera.viewMatrix();
        glm::mat4 model = glm::rotate(glm::mat4(1.0f), elapsed * rotationSpeed, glm::vec3(0.0f, 1.0f, 0.0f));
        glm::mat3 normalMat = glm::transpose(glm::inverse(glm::mat3(model)));

        // --- Render ---
        glViewport(0, 0, winW, winH);
        glClearColor(bgColor.r, bgColor.g, bgColor.b, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // --- Ground plane ---
        if (showGround) {
            groundShader.use();
            groundShader.setMat4("uView", glm::value_ptr(view));
            groundShader.setMat4("uProj", glm::value_ptr(proj));
            groundShader.setVec3("uColor1", 0.22f, 0.25f, 0.28f);
            groundShader.setVec3("uColor2", 0.15f, 0.17f, 0.20f);
            groundShader.setFloat("uGridSize", 0.5f);
            glBindVertexArray(groundVao);
            glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);
            check_gl("ground plane");
        }

        // --- Shadow pass (ray-traced on ground plane) ---
        if (showShadow && showGround && light.position.y > groundY) {
            glDisable(GL_DEPTH_TEST);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);

            float finalAlpha = std::min(1.0f, 1.2f * shadowIntensity * (1.0f - sphereAlpha * 0.5f));

            shadowShader.use();
            shadowShader.setMat4("uView", glm::value_ptr(view));
            shadowShader.setMat4("uProj", glm::value_ptr(proj));
            shadowShader.setVec3("uLightPos", light.position.x, light.position.y, light.position.z);
            shadowShader.setVec3("uSpherePos", 0.0f, 0.0f, 0.0f);
            shadowShader.setFloat("uSphereRadius", 1.0f);
            shadowShader.setVec3("uShadowColor", 0.0f, 0.0f, 0.0f);
            shadowShader.setFloat("uShadowAlpha", finalAlpha);
            shadowShader.setFloat("uSoftness", 1.5f);

            glBindVertexArray(groundVao);
            glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);

            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
            glEnable(GL_DEPTH_TEST);
            check_gl("shadow pass");
        }

#ifdef CUDA_ENABLED
        if (cudaEnabled)
            update_interop_texture(cudaTex, elapsed, cudaEffect, cudaIntensity, cudaTex.d_inputImage != nullptr);
#endif

        // --- Sphere ---
        bool blendSphere = sphereAlpha < 1.0f;
        if (blendSphere) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }

        sphereShader.use();
        sphereShader.setMat4("uModel", glm::value_ptr(model));
        sphereShader.setMat4("uView", glm::value_ptr(view));
        sphereShader.setMat4("uProj", glm::value_ptr(proj));
        sphereShader.setMat4("uNormalMatrix", glm::value_ptr(glm::mat4(normalMat)));
        sphereShader.setVec3("uLightPos", light.position.x, light.position.y, light.position.z);
        sphereShader.setVec3("uAmbientColor", light.ambientColor.x, light.ambientColor.y, light.ambientColor.z);
        sphereShader.setVec3("uDiffuseColor", light.diffuseColor.x, light.diffuseColor.y, light.diffuseColor.z);
        sphereShader.setVec3("uSpecularColor", light.specularColor.x, light.specularColor.y, light.specularColor.z);
        sphereShader.setFloat("uAmbientStrength", light.ambientStrength);
        sphereShader.setFloat("uShininess", light.shininess);
        sphereShader.setFloat("uLightIntensity", light.intensity);
        sphereShader.setFloat("uAlpha", sphereAlpha);
        sphereShader.setVec3("uCamPos", camera.position().x, camera.position().y, camera.position().z);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);

        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.indices.size()), GL_UNSIGNED_INT, nullptr);
        check_gl("sphere draw");

        if (blendSphere)
            glDisable(GL_BLEND);

        // --- Wireframe overlay ---
        if (showWireframe) {
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            glEnable(GL_POLYGON_OFFSET_LINE);
            glPolygonOffset(-0.5f, -0.5f);
            glDisable(GL_FRAMEBUFFER_SRGB);

            sphereShader.setVec3("uAmbientColor", 0.0f, 0.0f, 0.0f);
            sphereShader.setVec3("uDiffuseColor", 0.2f, 0.7f, 1.0f);
            sphereShader.setVec3("uSpecularColor", 0.0f, 0.0f, 0.0f);
            sphereShader.setFloat("uAmbientStrength", 1.0f);
            sphereShader.setFloat("uLightIntensity", 0.0f);
            sphereShader.setFloat("uAlpha", 1.0f);

            glBindVertexArray(vao);
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.indices.size()), GL_UNSIGNED_INT, nullptr);

            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            glDisable(GL_POLYGON_OFFSET_LINE);
            glEnable(GL_FRAMEBUFFER_SRGB);
            check_gl("wireframe");
        }

        // --- Light marker ---
        glDisable(GL_DEPTH_TEST);
        glBindBuffer(GL_ARRAY_BUFFER, markerVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(float) * 3, glm::value_ptr(light.position));
        glBindBuffer(GL_ARRAY_BUFFER, 0);

        markerShader.use();
        markerShader.setMat4("uView", glm::value_ptr(view));
        markerShader.setMat4("uProj", glm::value_ptr(proj));
        markerShader.setVec3("uColor", 1.0f, 0.8f, 0.2f);
        glBindVertexArray(markerVao);
        glDrawArrays(GL_POINTS, 0, 1);
        glEnable(GL_DEPTH_TEST);

        // --- ImGui ---
#ifdef IMGUI_ENABLED
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowSize(ImVec2(320, 480), ImGuiCond_FirstUseEver);
        ImGui::Begin("CudaSphere Controls", nullptr, ImGuiWindowFlags_AlwaysVerticalScrollbar);
        ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
        ImGui::Separator();
        ImGui::Text("Background");
        ImGui::ColorEdit3("Color", &bgColor.x);
        ImGui::Separator();
        ImGui::Text("Light");
        ImGui::SliderFloat("Yaw", &light.yaw, -3.14f, 3.14f);
        ImGui::SliderFloat("Pitch", &light.pitch, -1.4f, 1.4f);
        ImGui::SliderFloat("Radius", &light.radius, 0.5f, 5.0f);
        ImGui::ColorEdit3("Ambient", &light.ambientColor.x);
        ImGui::ColorEdit3("Diffuse", &light.diffuseColor.x);
        ImGui::ColorEdit3("Specular", &light.specularColor.x);
        ImGui::SliderFloat("Intensity", &light.intensity, 0.0f, 5.0f);
        ImGui::SliderFloat("Ambient Strength", &light.ambientStrength, 0.0f, 1.0f);
        ImGui::SliderFloat("Shininess", &light.shininess, 1.0f, 128.0f);
        ImGui::Separator();
        ImGui::Text("Sphere");
        ImGui::SliderFloat("Rotation Speed", &rotationSpeed, 0.0f, 3.0f);
        ImGui::SliderFloat("Alpha", &sphereAlpha, 0.0f, 1.0f);
        ImGui::Checkbox("Wireframe", &showWireframe);
#ifdef CUDA_ENABLED
        ImGui::Separator();
        ImGui::Text("CUDA");
        ImGui::Checkbox("CUDA Processing", &cudaEnabled);
        ImGui::SameLine();
        ImGui::TextColored(cudaEnabled ? ImVec4(0.2f, 0.8f, 0.2f, 1) : ImVec4(0.6f, 0.2f, 0.2f, 1),
                           cudaEnabled ? "ON" : "OFF");

        ImGui::Text("Kernel: %.3f ms", cudaTex.lastKernelTimeMs);
        ImGui::Text("Tex res: %d x %d", cudaTex.width, cudaTex.height);

        ImGui::SliderInt("Tex Size (log2)", &cudaTexSizeLog2, 6, 12);
        int newTexSize = 1 << cudaTexSizeLog2;
        if (newTexSize != cudaTexSize) {
            cudaTexSize = newTexSize;
            resize_interop_texture(cudaTex, cudaTexSize, cudaTexSize);
        }

        const char* effects[] = { "None", "Grayscale", "Sepia", "Invert", "Pixelate", "Wave" };
        ImGui::Combo("Effect", &cudaEffect, effects, IM_ARRAYSIZE(effects));
        if (cudaEffect > 0)
            ImGui::SliderFloat("Intensity", &cudaIntensity, 0.0f, 1.0f);
        ImGui::Text("Input: %s", cudaTex.d_inputImage ? "loaded" : "procedural");

        if (ImGui::Button("Benchmark 5s (CUDA ON)")) {
            benchmarkRunning = true;
            benchmarkStartTime = elapsed;
            benchmarkFrames = 0;
            benchmarkFpsSum = 0.0f;
            cudaEnabled = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Benchmark 5s (CUDA OFF)")) {
            benchmarkRunning = true;
            benchmarkStartTime = elapsed;
            benchmarkFrames = 0;
            benchmarkFpsSum = 0.0f;
            cudaEnabled = false;
        }
        if (benchmarkRunning) {
            ImGui::Text("Benchmark running...");
            if (benchmarkFrames > 0) {
                float avgFps = benchmarkFpsSum / benchmarkFrames;
                ImGui::Text("Avg FPS: %.1f", avgFps);
                benchmarkResult = avgFps;
            }
        } else if (benchmarkResult > 0.0f) {
            ImGui::Text("Last benchmark: %.1f FPS", benchmarkResult);
        }
#endif
        ImGui::Separator();
        ImGui::Text("Scene");
        ImGui::Checkbox("Ground", &showGround);
        ImGui::Checkbox("Shadow", &showShadow);
        ImGui::SliderFloat("Shadow Intensity", &shadowIntensity, 0.0f, 2.0f);
        ImGui::Text("Camera");
        ImGui::Text("Distance: %.2f", camera.distance());
        ImGui::End();

        ImGui::SetNextWindowPos(ImVec2(0, winH - 28), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(static_cast<float>(winW), 28), ImGuiCond_Always);
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0.5f));
        ImGui::Begin("Controls", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
        ImGui::Text("LMB: move light  |  RMB: orbit  |  Scroll: zoom  |  [G]round  |  [W]ireframe  |  [S]hadow  |  Drag image: texture  |  Esc: exit");
        ImGui::End();
        ImGui::PopStyleColor();

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
#endif

        {
            static int frameCount = 0;
            static float fpsTimer = 0.0f;
            static float currentFps = 60.0f;
            frameCount++;
            float dt = std::chrono::duration<float>(std::chrono::steady_clock::now() - now).count();
            fpsTimer += dt;
            if (fpsTimer >= 1.0f) {
                currentFps = static_cast<float>(frameCount) / fpsTimer;
                char title[64];
                snprintf(title, sizeof(title), "CudaSphere  [%.0f FPS]", currentFps);
                SDL_SetWindowTitle(window, title);
                frameCount = 0;
                fpsTimer = 0.0f;
            }

#ifdef CUDA_ENABLED
            if (benchmarkRunning) {
                benchmarkFrames++;
                benchmarkFpsSum += currentFps;
                if (elapsed - benchmarkStartTime >= 5.0f) {
                    benchmarkRunning = false;
                    benchmarkResult = benchmarkFpsSum / benchmarkFrames;
                }
            }
#endif
        }

        SDL_GL_SwapWindow(window);
    }

    // --- Cleanup ---
    glDeleteBuffers(1, &ebo);
    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &markerVbo);
    glDeleteVertexArrays(1, &markerVao);
    glDeleteBuffers(1, &groundEbo);
    glDeleteBuffers(1, &groundVbo);
    glDeleteVertexArrays(1, &groundVao);

#ifdef CUDA_ENABLED
    destroy_interop_texture(cudaTex);
#else
    glDeleteTextures(1, &texture);
#endif

#ifdef IMGUI_ENABLED
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
#endif

    SDL_GL_DeleteContext(glctx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
