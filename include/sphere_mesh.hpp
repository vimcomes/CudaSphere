#pragma once

#include <vector>

// Формат вершины сферы: позиция, нормаль, UV
struct Vertex {
    float position[3];
    float normal[3];
    float texcoord[2];
};

// Контейнер для данных сетки
struct SphereMesh {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
};

// Генерация UV-сферы (stacks по вертикали, slices по горизонтали)
SphereMesh generate_sphere(int stacks, int slices);
