#include <SDL2/SDL.h>
#include <GL/glew.h>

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
#include "stb_image.h"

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

static void check_gl(const char* stage) {
    GLenum err = glGetError();
    if (err != GL_NO_ERROR)
        std::cerr << "GL error [" << stage << "]: 0x" << std::hex << err << std::dec << std::endl;
}

struct Light {
    glm::vec3 position{1.5f, 1.5f, 1.5f};
    glm::vec3 ambientColor{1.0f, 1.0f, 1.0f};
    glm::vec3 diffuseColor{1.0f, 1.0f, 1.0f};
    glm::vec3 specularColor{0.5f, 0.5f, 0.5f};
    float ambientStrength = 0.15f;
    float shininess = 32.0f;
    float yaw = -0.6f;
    float pitch = 0.6f;
    float radius = 2.5f;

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

    std::string texturePath = (argc > 1) ? argv[1] : "texture.png";
    GLuint texture = load_texture(texturePath);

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

    // ---------- Camera ----------
    Camera camera;

    // ---------- Input ----------
    InputManager input;

    input.bindKey(SDLK_ESCAPE, [&]() { SDL_Event q; q.type = SDL_QUIT; SDL_PushEvent(&q); });
    input.bindScroll([&](float dy) { camera.zoom(-dy * 0.5f); });

    // ---------- Lighting ----------
    Light light;

    // ---------- Timing ----------
    auto start = std::chrono::steady_clock::now();

#ifdef IMGUI_ENABLED
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    ImGui::StyleColorsDark();
    ImGui_ImplSDL2_InitForOpenGL(window, glctx);
    ImGui_ImplOpenGL3_Init("#version 330 core");
#endif

    // ---------- Main Loop ----------
    bool running = true;
    int winW = width, winH = height;
    float rotationSpeed = 1.0f;

    while (running) {
        input.processEvents(running);

        // --- Input state ---
        bool leftDown = input.isMouseDown(SDL_BUTTON_LEFT);
        bool rightDown = input.isMouseDown(SDL_BUTTON_RIGHT);
        int mx = input.mouseX(), my = input.mouseY();
        static int prevMX = mx, prevMY = my;
        int dx = mx - prevMX, dy = my - prevMY;
        prevMX = mx; prevMY = my;

        if (leftDown && !rightDown) {
            light.yaw += static_cast<float>(dx) * 0.01f;
            light.pitch += static_cast<float>(dy) * 0.01f;
            light.pitch = glm::clamp(light.pitch, -1.4f, 1.4f);
        }
        if (rightDown) {
            camera.orbit(-static_cast<float>(dx) * 0.005f, static_cast<float>(dy) * 0.005f);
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
        glClearColor(0.05f, 0.07f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Sphere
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

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);

        glBindVertexArray(vao);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(mesh.indices.size()), GL_UNSIGNED_INT, nullptr);
        check_gl("sphere draw");

        // Light marker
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

        ImGui::Begin("CudaSphere Controls");
        ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
        ImGui::Separator();
        ImGui::Text("Light");
        ImGui::SliderFloat("Yaw", &light.yaw, -3.14f, 3.14f);
        ImGui::SliderFloat("Pitch", &light.pitch, -1.4f, 1.4f);
        ImGui::SliderFloat("Radius", &light.radius, 0.5f, 5.0f);
        ImGui::ColorEdit3("Ambient", &light.ambientColor.x);
        ImGui::ColorEdit3("Diffuse", &light.diffuseColor.x);
        ImGui::ColorEdit3("Specular", &light.specularColor.x);
        ImGui::SliderFloat("Ambient Strength", &light.ambientStrength, 0.0f, 1.0f);
        ImGui::SliderFloat("Shininess", &light.shininess, 1.0f, 128.0f);
        ImGui::Separator();
        ImGui::Text("Sphere");
        ImGui::SliderFloat("Rotation Speed", &rotationSpeed, 0.0f, 3.0f);
        ImGui::Text("Camera");
        ImGui::Text("Distance: %.2f", camera.distance());
        ImGui::End();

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
        }

        SDL_GL_SwapWindow(window);
    }

    // --- Cleanup ---
    glDeleteBuffers(1, &ebo);
    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
    glDeleteBuffers(1, &markerVbo);
    glDeleteVertexArrays(1, &markerVao);
    glDeleteTextures(1, &texture);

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
