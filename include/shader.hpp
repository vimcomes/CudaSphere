#pragma once

#include <string>
#include <unordered_map>
#include <GL/glew.h>

class Shader {
public:
    Shader() = default;
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    Shader(Shader&& other) noexcept;
    Shader& operator=(Shader&& other) noexcept;

    bool compile(const std::string& vertexSrc, const std::string& fragmentSrc, std::string& error);
    void use() const;
    GLuint id() const { return program_; }

    void setInt(const std::string& name, int value) const;
    void setMat4(const std::string& name, const float* value) const;
    void setVec3(const std::string& name, float x, float y, float z) const;
    void setFloat(const std::string& name, float value) const;

private:
    GLint location(const std::string& name) const;

    GLuint program_ = 0;
    mutable std::unordered_map<std::string, GLint> uniformCache_;
};
