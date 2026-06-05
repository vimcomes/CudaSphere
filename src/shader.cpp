#include "shader.hpp"
#include <iostream>
#include <vector>

Shader::~Shader() {
    if (program_)
        glDeleteProgram(program_);
}

Shader::Shader(Shader&& other) noexcept
    : program_(other.program_)
{
    other.program_ = 0;
}

Shader& Shader::operator=(Shader&& other) noexcept {
    if (this != &other) {
        if (program_)
            glDeleteProgram(program_);
        program_ = other.program_;
        other.program_ = 0;
        uniformCache_.clear();
    }
    return *this;
}

static GLuint compile_stage(GLenum type, const std::string& src, std::string& error) {
    GLuint shader = glCreateShader(type);
    const char* csrc = src.c_str();
    glShaderSource(shader, 1, &csrc, nullptr);
    glCompileShader(shader);
    GLint status = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (!status) {
        GLint len = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log(static_cast<size_t>(len) + 1);
        glGetShaderInfoLog(shader, len, nullptr, log.data());
        error.assign(log.data());
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool Shader::compile(const std::string& vertexSrc, const std::string& fragmentSrc, std::string& error) {
    GLuint vs = compile_stage(GL_VERTEX_SHADER, vertexSrc, error);
    if (!vs) return false;
    GLuint fs = compile_stage(GL_FRAGMENT_SHADER, fragmentSrc, error);
    if (!fs) {
        glDeleteShader(vs);
        return false;
    }

    program_ = glCreateProgram();
    glAttachShader(program_, vs);
    glAttachShader(program_, fs);
    glLinkProgram(program_);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint status = 0;
    glGetProgramiv(program_, GL_LINK_STATUS, &status);
    if (!status) {
        GLint len = 0;
        glGetProgramiv(program_, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log(static_cast<size_t>(len) + 1);
        glGetProgramInfoLog(program_, len, nullptr, log.data());
        error.assign(log.data());
        glDeleteProgram(program_);
        program_ = 0;
        return false;
    }
    return true;
}

void Shader::use() const {
    glUseProgram(program_);
}

GLint Shader::location(const std::string& name) const {
    auto it = uniformCache_.find(name);
    if (it != uniformCache_.end())
        return it->second;
    GLint loc = glGetUniformLocation(program_, name.c_str());
    uniformCache_[name] = loc;
    return loc;
}

void Shader::setInt(const std::string& name, int value) const {
    GLint loc = location(name);
    if (loc >= 0) glUniform1i(loc, value);
}

void Shader::setMat4(const std::string& name, const float* value) const {
    GLint loc = location(name);
    if (loc >= 0) glUniformMatrix4fv(loc, 1, GL_FALSE, value);
}

void Shader::setVec3(const std::string& name, float x, float y, float z) const {
    GLint loc = location(name);
    if (loc >= 0) glUniform3f(loc, x, y, z);
}

void Shader::setFloat(const std::string& name, float value) const {
    GLint loc = location(name);
    if (loc >= 0) glUniform1f(loc, value);
}
