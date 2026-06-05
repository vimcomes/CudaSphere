#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

class Camera {
public:
    Camera();

    void setTarget(const glm::vec3& target);
    void setDistance(float dist);
    void setYaw(float yaw);
    void setPitch(float pitch);
    void orbit(float dyaw, float dpitch);
    void zoom(float delta);

    glm::mat4 viewMatrix() const;
    glm::mat4 projectionMatrix(float fov, float aspect, float nearP, float farP) const;

    glm::vec3 position() const;
    float distance() const { return distance_; }

private:
    void update();

    glm::vec3 target_{0.0f, 0.0f, 0.0f};
    float distance_ = 3.0f;
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    glm::vec3 pos_{0.0f, 0.0f, 3.0f};
};
