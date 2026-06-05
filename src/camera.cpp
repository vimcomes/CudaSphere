#include "camera.hpp"

Camera::Camera() {
    update();
}

void Camera::setTarget(const glm::vec3& target) {
    target_ = target;
    update();
}

void Camera::setDistance(float dist) {
    distance_ = std::max(0.5f, dist);
    update();
}

void Camera::setYaw(float yaw) {
    yaw_ = yaw;
    update();
}

void Camera::setPitch(float pitch) {
    pitch_ = glm::clamp(pitch, -glm::half_pi<float>() + 0.01f, glm::half_pi<float>() - 0.01f);
    update();
}

void Camera::orbit(float dyaw, float dpitch) {
    yaw_ += dyaw;
    pitch_ = glm::clamp(pitch_ + dpitch, -glm::half_pi<float>() + 0.01f, glm::half_pi<float>() - 0.01f);
    update();
}

void Camera::zoom(float delta) {
    distance_ = std::max(0.5f, distance_ + delta);
    update();
}

void Camera::update() {
    pos_.x = target_.x + distance_ * cosf(pitch_) * sinf(yaw_);
    pos_.y = target_.y + distance_ * sinf(pitch_);
    pos_.z = target_.z + distance_ * cosf(pitch_) * cosf(yaw_);
}

glm::mat4 Camera::viewMatrix() const {
    return glm::lookAt(pos_, target_, glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::mat4 Camera::projectionMatrix(float fov, float aspect, float nearP, float farP) const {
    return glm::perspective(fov, aspect, nearP, farP);
}

glm::vec3 Camera::position() const {
    return pos_;
}
