#pragma once
#include "render/Renderer.h"

class StainedGlassDome {
public:
    ~StainedGlassDome();
    bool init();
    void draw(const glm::mat4& vp, const glm::vec3& eye, const EnvironmentLighting& env,
              const RenderSettings& cfg, const ForwardLight& light, float lampScale) const;

private:
    Shader shader;
    GLuint vao = 0, vbo = 0, ebo = 0;
    GLsizei indexCount = 0;
};
