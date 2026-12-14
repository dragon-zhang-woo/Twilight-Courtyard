#pragma once
#include "render/Renderer.h"

class FountainWater {
public:
    ~FountainWater();
    bool init();
    void draw(const glm::mat4& vp, const glm::vec3& eye, const EnvironmentLighting& env,
              const RenderSettings& cfg, const ForwardLight& light, float time, float lamps) const;
private:
    Shader shader;
    GLuint vao = 0, slopes = 0;
};
