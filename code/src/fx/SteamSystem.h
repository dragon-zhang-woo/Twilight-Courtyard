#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include "core/Shader.h"
#include <vector>

class SteamSystem {
public:
    ~SteamSystem();
    bool init(const glm::vec3& emitterOrigin, int count = 36);
    void update(float dt);
    void draw(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& tint) const;

    bool enabled = true;

private:
    struct Particle {
        glm::vec3 pos{0.0f};
        glm::vec3 vel{0.0f};
        float age = 0.0f;
        float life = 2.5f;
        float phase = 0.0f;
    };
    struct InstanceData {
        glm::vec3 pos;
        float size;
        float alpha;
    };

    glm::vec3 origin{0.0f};
    std::vector<Particle> particles;
    mutable std::vector<InstanceData> gpuData;
    GLuint vao = 0, quadVbo = 0, instVbo = 0;
    Shader shader;

    void respawn(Particle& p, float initialAgeFrac);
};
