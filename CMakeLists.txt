cmake_minimum_required(VERSION 3.18)

option(CUDA_ENABLED "Build with CUDA support" ON)

if(CUDA_ENABLED)
    project(CudaSphere LANGUAGES CXX CUDA)
    set(CMAKE_CUDA_STANDARD 17)
    set(CMAKE_CUDA_ARCHITECTURES 89)
else()
    project(CudaSphere LANGUAGES CXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --------------------- Warnings & Sanitizers ---------------------
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic -Werror=return-type")
if(NOT CUDA_ENABLED)
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -fsanitize=address,undefined -g3 -O1")
    set(CMAKE_EXE_LINKER_FLAGS_DEBUG "${CMAKE_EXE_LINKER_FLAGS_DEBUG} -fsanitize=address,undefined")
endif()
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3 -DNDEBUG -march=native")

# --------------------- Options ---------------------
option(IMGUI_ENABLED "Build with ImGui debug overlay" ON)

# --------------------- Dependencies ---------------------
find_package(OpenGL REQUIRED)
find_package(SDL2 REQUIRED)
find_package(GLEW REQUIRED)
find_package(PNG REQUIRED)
find_package(glm REQUIRED)

# --------------------- ImGui (FetchContent) ---------------------
if(IMGUI_ENABLED)
    include(FetchContent)
    FetchContent_Declare(
        imgui
        GIT_REPOSITORY  https://github.com/ocornut/imgui.git
        GIT_TAG         v1.91.8
        GIT_SHALLOW     TRUE
    )
    FetchContent_MakeAvailable(imgui)

    set(IMGUI_SOURCES
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl2.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )
    add_library(imgui_lib STATIC ${IMGUI_SOURCES})
    target_include_directories(imgui_lib PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
    )
    target_link_libraries(imgui_lib PUBLIC SDL2::SDL2 OpenGL::GL GLEW::GLEW)
    add_compile_definitions(IMGUI_ENABLED)
endif()

# --------------------- Sources ---------------------
set(SOURCES
    src/main.cpp
    src/shader.cpp
    src/sphere_mesh.cpp
    src/stb_image.cpp
    src/camera.cpp
    src/input_manager.cpp
)

if(CUDA_ENABLED)
    list(APPEND SOURCES
        src/texture_loader.cpp
        cuda/kernel.cu
    )
endif()

add_executable(cuda_sphere ${SOURCES})

target_include_directories(cuda_sphere PRIVATE
    ${SDL2_INCLUDE_DIRS}
    ${GLEW_INCLUDE_DIRS}
    ${PNG_INCLUDE_DIR}
    ${GLM_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CUDA_TOOLKIT_INCLUDE_DIRECTORIES}
)

target_link_libraries(cuda_sphere PRIVATE
    OpenGL::GL
    SDL2::SDL2
    GLEW::GLEW
    PNG::PNG
    glm::glm
)

if(IMGUI_ENABLED)
    target_link_libraries(cuda_sphere PRIVATE imgui_lib)
    target_compile_definitions(cuda_sphere PRIVATE IMGUI_ENABLED)
endif()

if(CUDA_ENABLED)
    target_compile_definitions(cuda_sphere PRIVATE CUDA_ENABLED)
    target_include_directories(cuda_sphere PRIVATE ${CMAKE_CUDA_TOOLKIT_INCLUDE_DIRECTORIES})
    target_link_libraries(cuda_sphere PRIVATE cudart_static)
endif()

# Working directory set to CMAKE_SOURCE_DIR so shaders/ and texture paths resolve
set_target_properties(cuda_sphere PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)

# --------------------- Copy shaders to build dir ---------------------
file(COPY ${CMAKE_SOURCE_DIR}/shaders DESTINATION ${CMAKE_BINARY_DIR})
