#include "fx/EmberSystem.h"
#include <algorithm>
#include <cmath>
#include <cstddef>

float EmberSystem::rand01() {
    unsigned int x = rngState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState = x;
    return (float)(x & 0x00FFFFFFu) / 16777216.0f;
}

bool EmberSystem::init(const std::vector<glm::vec3>& emitterOrigins, int perEmitter) {
    emitters = emitterOrigins;
    if (emitters.empty()) return true;
    if (!shader.load("shaders/ember.vert", "shaders/ember.frag")) return false;

    const int total = (int)emitters.size() * std::max(perEmitter, 1);
    particles.resize(total);
    gpuData.resize(total);
    for (int i = 0; i < total; ++i) {
        particles[i].emitterIdx = i % (int)emitters.size();
        respawn(particles[i], rand01());
    }

    static const float kQuad[] = {
        -0.5f, -0.5f,  0.5f, -0.5f,  0.5f,  0.5f,
        -0.5f, -0.5f,  0.5f,  0.5f, -0.5f,  0.5f
    };

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &quadVbo);
    glGenBuffers(1, &instVbo);
    glBindVertexArray(vao);

    glBindBuffer(GL_ARRAY_BUFFER, quadVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kQuad), kQuad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    glBindBuffer(GL_ARRAY_BUFFER, instVbo);
    glBufferData(GL_ARRAY_BUFFER, total * sizeof(InstanceData), nullptr, GL_STREAM_DRAW);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, pos));
    glVertexAttribDivisor(1, 1);

    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, size));
    glVertexAttribDivisor(2, 1);

    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, colorAlpha));
    glVertexAttribDivisor(3, 1);

    glBindVertexArray(0);
    return true;
}

void EmberSystem::respawn(Particle& p, float initialAgeFrac) {
    const glm::vec3& origin = emitters[p.emitterIdx];
    float angle = rand01() * 6.2831853f;
    float r = 0.04f + 0.13f * rand01();
    p.pos = origin + glm::vec3(std::cos(angle) * r, -0.05f + 0.16f * rand01(), std::sin(angle) * r);
    p.vel = glm::vec3((rand01() - 0.5f) * 0.18f,
                      0.32f + 0.42f * rand01(),
                      (rand01() - 0.5f) * 0.18f);
    p.life = 1.15f + 1.25f * rand01();
    p.age = p.life * initialAgeFrac;
    p.baseSize = 0.026f + 0.028f * rand01();
    p.phase = rand01() * 6.2831853f;
    if (initialAgeFrac > 0.0f) {
        p.pos += p.vel * p.age;
    }
}

void EmberSystem::update(float dt, float elapsedTime) {
    if (!enabled || emitters.empty() || dt <= 0.0f) return;
    for (auto& p : particles) {
        p.age += dt;
        if (p.age >= p.life) {
            respawn(p, 0.0f);
            continue;
        }
        float swirlX = std::sin(elapsedTime * 2.6f + p.phase + p.pos.y * 2.5f) * 0.24f;
        float swirlZ = std::cos(elapsedTime * 2.3f + p.phase * 1.3f + p.pos.y * 2.1f) * 0.24f;
        p.pos.x += (p.vel.x + swirlX) * dt;
        p.pos.y += p.vel.y * dt;
        p.pos.z += (p.vel.z + swirlZ) * dt;
        p.vel.y *= std::max(0.0f, 1.0f - 0.28f * dt);
    }
}

void EmberSystem::draw(const glm::mat4& view, const glm::mat4& proj, float intensityScale, float bloomThreshold) const {
    const float eff = intensity * intensityScale;
    if (!enabled || emitters.empty() || eff <= 0.02f) return;

    for (size_t i = 0; i < particles.size(); ++i) {
        const auto& p = particles[i];
        float u = std::clamp(p.age / std::max(p.life, 0.01f), 0.0f, 1.0f);
        float fadeIn = std::clamp(u / 0.14f, 0.0f, 1.0f);
        float fadeOut = std::pow(1.0f - u, 1.35f);
        float twinkle = 0.78f + 0.22f * std::sin(p.age * 16.0f + p.phase);
        float alpha = fadeIn * fadeOut * twinkle * std::clamp(eff, 0.0f, 1.35f);

        // Hot incandescent yellow-orange -> cooling deep amber red
        glm::vec3 hotColor(3.6f, 1.85f, 0.42f);
        glm::vec3 midColor(2.6f, 0.85f, 0.14f);
        glm::vec3 coolColor(1.1f, 0.22f, 0.04f);
        glm::vec3 hdr = (u < 0.45f)
            ? glm::mix(hotColor, midColor, u / 0.45f)
            : glm::mix(midColor, coolColor, (u - 0.45f) / 0.55f);

        gpuData[i].pos = p.pos;
        gpuData[i].size = p.baseSize * (0.55f + 0.65f * fadeOut);
        gpuData[i].colorAlpha = glm::vec4(hdr * eff, alpha);
    }

    glBindBuffer(GL_ARRAY_BUFFER, instVbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, gpuData.size() * sizeof(InstanceData), gpuData.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);

    shader.use();
    shader.setMat4("uView", view);
    shader.setMat4("uProj", proj);
    shader.setFloat("uBloomThreshold", bloomThreshold);

    glBindVertexArray(vao);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)gpuData.size());
    glBindVertexArray(0);

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

EmberSystem::~EmberSystem() {
    if (vao) glDeleteVertexArrays(1, &vao);
    if (quadVbo) glDeleteBuffers(1, &quadVbo);
    if (instVbo) glDeleteBuffers(1, &instVbo);
}
