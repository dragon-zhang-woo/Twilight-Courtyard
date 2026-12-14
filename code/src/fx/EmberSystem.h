#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include "core/Shader.h"
#include <vector>

// Instanced additive HDR ember particle system anchored to lantern EMBER_* markers.
class EmberSystem {
public:
    ~EmberSystem();
    bool init(const std::vector<glm::vec3>& emitterOrigins, int perEmitter = 18);
    void update(float dt, float elapsedTime);
    void draw(const glm::mat4& view, const glm::mat4& proj, float intensityScale, float bloomThreshold) const;

    bool enabled = true;
    float intensity = 1.0f;

private:
    struct Particle {
        int emitterIdx = 0;
        glm::vec3 pos{0.0f};
        glm::vec3 vel{0.0f};
        float age = 0.0f;
        float life = 1.6f;
        float baseSize = 0.045f;
        float phase = 0.0f;
    };
    struct InstanceData {
        glm::vec3 pos;
        float size;
        glm::vec4 colorAlpha;
    };

    std::vector<glm::vec3> emitters;
    std::vector<Particle> particles;
    mutable std::vector<InstanceData> gpuData;
    GLuint vao = 0, quadVbo = 0, instVbo = 0;
    Shader shader;
    unsigned int rngState = 2463534242u;

    float rand01();
    void respawn(Particle& p, float initialAgeFrac);
};
