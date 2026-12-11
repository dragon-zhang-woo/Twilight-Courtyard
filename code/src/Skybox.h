#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include "Shader.h"
#include <string>

class Skybox {
public:
    bool init(const std::string& baseDir);
    void draw(const glm::mat4& view, const glm::mat4& proj, int presetIndex, float bloomThreshold = 1.0f) const;
    GLuint cubemapId(int presetIndex) const;

private:
    GLuint vao = 0, vbo = 0;
    GLuint cubemaps[4] = {0, 0, 0, 0};  // 0: Sunset, 1: Morning, 2: Night, 3: Deep Space
    Shader shader;
};
