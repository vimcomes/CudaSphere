cmake_minimum_required(VERSION 3.18)

project(CudaSphere LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --------------------- Warnings & Sanitizers ---------------------
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic -Werror=return-type")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -fsanitize=address,undefined -g3 -O1")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3 -DNDEBUG -march=native")
set(CMAKE_EXE_LINKER_FLAGS_DEBUG "${CMAKE_EXE_LINKER_FLAGS_DEBUG} -fsanitize=address,undefined")

# --------------------- Options ---------------------
option(CUDA_ENABLED "Build with CUDA support" OFF)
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

# --------------------- CUDA ---------------------
if(CUDA_ENABLED)
    enable_language(CUDA)
    find_package(CUDA REQUIRED)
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

add_executable(cuda_sphere ${SOURCES})

target_include_directories(cuda_sphere PRIVATE
    ${SDL2_INCLUDE_DIRS}
    ${GLEW_INCLUDE_DIRS}
    ${PNG_INCLUDE_DIR}
    ${GLM_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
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
    target_sources(cuda_sphere PRIVATE
        src/texture_loader.cpp
    )
    target_include_directories(cuda_sphere PRIVATE ${CUDA_INCLUDE_DIRS})
    target_link_libraries(cuda_sphere PRIVATE ${CUDA_LIBRARIES})
endif()

# Working directory set to CMAKE_SOURCE_DIR so shaders/ and texture paths resolve
set_target_properties(cuda_sphere PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)

# --------------------- Copy shaders to build dir ---------------------
file(COPY ${CMAKE_SOURCE_DIR}/shaders DESTINATION ${CMAKE_BINARY_DIR})
