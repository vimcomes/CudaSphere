#include "sphere_mesh.hpp"

#include <cmath>
#include <numbers>

// Простейшая генерация UV-сферы (радиус 1)
SphereMesh generate_sphere(int stacks, int slices) {
    SphereMesh mesh;
    for (int i = 0; i <= stacks; ++i) {
        float v = static_cast<float>(i) / static_cast<float>(stacks);
        float phi = v * static_cast<float>(std::numbers::pi);
        float sinPhi = sinf(phi);
        float cosPhi = cosf(phi);

        for (int j = 0; j <= slices; ++j) {
            float u = static_cast<float>(j) / static_cast<float>(slices);
            float theta = u * 2.0f * static_cast<float>(std::numbers::pi);
            float sinTheta = sinf(theta);
            float cosTheta = cosf(theta);

            Vertex vert{};
            vert.position[0] = sinPhi * cosTheta;
            vert.position[1] = cosPhi;
            vert.position[2] = sinPhi * sinTheta;

            vert.normal[0] = vert.position[0];
            vert.normal[1] = vert.position[1];
            vert.normal[2] = vert.position[2];

            vert.texcoord[0] = u;
            vert.texcoord[1] = 1.0f - v;

            mesh.vertices.push_back(vert);
        }
    }

    const int stride = slices + 1;
    for (int i = 0; i < stacks; ++i) {
        for (int j = 0; j < slices; ++j) {
            int i0 = i * stride + j;
            int i1 = (i + 1) * stride + j;
            int i2 = (i + 1) * stride + (j + 1);
            int i3 = i * stride + (j + 1);

            mesh.indices.push_back(i0);
            mesh.indices.push_back(i1);
            mesh.indices.push_back(i2);

            mesh.indices.push_back(i0);
            mesh.indices.push_back(i2);
            mesh.indices.push_back(i3);
        }
    }
    return mesh;
}
