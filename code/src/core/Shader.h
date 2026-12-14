#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <unordered_map>
#include <utility>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

// Shader program wrapper (adapted from LearnOpenGL, CC BY 4.0).
class Shader {
public:
    GLuint id = 0;

    Shader() = default;
    ~Shader() { if (id) glDeleteProgram(id); }
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;
    Shader(Shader&& other) noexcept { *this = std::move(other); }
    Shader& operator=(Shader&& other) noexcept {
        if (this != &other) {
            if (id) glDeleteProgram(id);
            id = std::exchange(other.id, 0);
            locations = std::move(other.locations);
            other.locations.clear();
        }
        return *this;
    }
    Shader(const std::string& vertPath, const std::string& fragPath) { load(vertPath, fragPath); }

    bool load(const std::string& vertPath, const std::string& fragPath) {
        std::string vs = readFile(vertPath), fs = readFile(fragPath);
        if (vs.empty() || fs.empty()) return false;
        GLuint v = compile(GL_VERTEX_SHADER, vs, vertPath);
        GLuint f = compile(GL_FRAGMENT_SHADER, fs, fragPath);
        GLuint program = glCreateProgram();
        glAttachShader(program, v);
        glAttachShader(program, f);
        glLinkProgram(program);
        GLint ok = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[2048];
            glGetProgramInfoLog(program, sizeof(log), nullptr, log);
            std::cerr << "[Shader] link failed (" << vertPath << " + " << fragPath << "): " << log << "\n";
        }
        glDeleteShader(v);
        glDeleteShader(f);
        if (!ok) { glDeleteProgram(program); return false; }
        if (id) glDeleteProgram(id);
        id = program;
        locations.clear();
        return true;
    }

    void use() const { glUseProgram(id); }
    void setInt(const char* n, int v) const { glUniform1i(location(n), v); }
    void setFloat(const char* n, float v) const { glUniform1f(location(n), v); }
    void setVec2(const char* n, const glm::vec2& v) const { glUniform2fv(location(n), 1, glm::value_ptr(v)); }
    void setVec3(const char* n, const glm::vec3& v) const { glUniform3fv(location(n), 1, glm::value_ptr(v)); }
    void setMat4(const char* n, const glm::mat4& m) const { glUniformMatrix4fv(location(n), 1, GL_FALSE, glm::value_ptr(m)); }
    void setMat4Array(const char* n, const glm::mat4* mats, int count) const {
        glUniformMatrix4fv(location(n), count, GL_FALSE, glm::value_ptr(mats[0]));
    }

    GLint location(const char* name) const {
        auto entry = locations.try_emplace(name, -1);
        if (entry.second) entry.first->second = glGetUniformLocation(id, name);
        return entry.first->second;
    }

private:
    mutable std::unordered_map<std::string, GLint> locations;
    static std::string readFile(const std::string& path) {
        std::ifstream in(path, std::ios::binary);
        if (!in) { std::cerr << "[Shader] cannot open " << path << "\n"; return {}; }
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }
    static GLuint compile(GLenum type, const std::string& src, const std::string& name) {
        GLuint s = glCreateShader(type);
        const char* p = src.c_str();
        glShaderSource(s, 1, &p, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[2048];
            glGetShaderInfoLog(s, sizeof(log), nullptr, log);
            std::cerr << "[Shader] compile failed (" << name << "): " << log << "\n";
        }
        return s;
    }
};
