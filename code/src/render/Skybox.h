#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include "core/Shader.h"
#include <string>

class Skybox {
public:
    ~Skybox();
    bool init(const std::string& baseDir);
    void draw(const glm::mat4& view, const glm::mat4& proj, int presetIndex, float bloomThreshold = 1.0f,
              int presetB = -1, float blend = 0.0f) const;
    GLuint cubemapId(int presetIndex) const;

private:
    GLuint vao = 0, vbo = 0;
    GLuint cubemaps[3] = {};
    Shader shader;
};
