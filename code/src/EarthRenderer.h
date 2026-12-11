#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include "Shader.h"
#include <vector>

// Renders the Giant Rotating Earth (NASA textures + drifting clouds + city lights +
// Rayleigh atmospheric halo) plus deep-space stardust & occasional shooting stars!
class EarthRenderer {
public:
    bool init();
    void update(float dt, float elapsed);
    void draw(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
              const glm::vec3& earthSunDir, int moodPreset, float bloomThreshold) const;

    float earthSpinSpeed = 0.016f;
    float cloudDriftSpeed = 0.008f;
    bool enableStardust = true;

private:
    GLuint sphereVao = 0, sphereVbo = 0, sphereEbo = 0;
    GLsizei sphereIndices = 0;

    GLuint dayTex = 0, specTex = 0, cloudTex = 0, nightTex = 0;
    Shader earthShader;
    Shader haloShader;

    // Floating lunar stardust & cyberpunk memory motes
    struct Dust {
        glm::vec3 base{0.0f};
        float phase = 0.0f;
        float speed = 0.4f;
        float size = 0.02f;
    };
    struct DustGpu {
        glm::vec3 pos;
        float size;
        float alpha;
    };
    std::vector<Dust> dust;
    mutable std::vector<DustGpu> dustGpu;
    GLuint dustVao = 0, dustQuadVbo = 0, dustInstVbo = 0;
    Shader dustShader;

    float earthAngle = -1.15f;  // Shows dramatic Africa/Europe/Atlantic oceans & golden clouds at start!
    float cloudOffset = 0.0f;
    float curTime = 0.0f;
};
