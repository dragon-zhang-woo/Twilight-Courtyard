#include "fx/SteamSystem.h"

#include <cmath>
#include <cstdlib>

namespace {
float rand01() { return (float)std::rand() / (float)RAND_MAX; }
}

bool SteamSystem::init(const glm::vec3& emitterOrigin, int count) {
    origin = emitterOrigin;
    if (!shader.load("shaders/steam.vert", "shaders/steam.frag")) return false;

    particles.resize(count);
    gpuData.resize(count);
    for (int i = 0; i < count; ++i) {
        respawn(particles[i], (float)i / (float)count);
    }

    static const float kQuad[] = {
        -0.5f, -0.5f,  0.5f, -0.5f,  0.5f, 0.5f,
        -0.5f, -0.5f,  0.5f,  0.5f, -0.5f, 0.5f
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
    glBufferData(GL_ARRAY_BUFFER, count * sizeof(InstanceData), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, pos));
    glVertexAttribDivisor(1, 1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, size));
    glVertexAttribDivisor(2, 1);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, alpha));
    glVertexAttribDivisor(3, 1);
    glBindVertexArray(0);
    return true;
}

void SteamSystem::respawn(Particle& p, float initialAgeFrac) {
    float ang = rand01() * 6.28318f;
    float rad = std::sqrt(rand01()) * 0.085f;
    p.life = 2.0f + rand01() * 1.4f;
    p.age = initialAgeFrac * p.life;
    p.phase = rand01() * 6.28318f;
    p.vel = glm::vec3((rand01() - 0.5f) * 0.04f, 0.20f + rand01() * 0.11f, (rand01() - 0.5f) * 0.04f);
    p.pos = origin + glm::vec3(std::cos(ang) * rad, 0.0f, std::sin(ang) * rad) + p.vel * p.age;
}

void SteamSystem::update(float dt) {
    for (auto& p : particles) {
        p.age += dt;
        if (p.age >= p.life) {
            respawn(p, 0.0f);
            continue;
        }
        float swirl = p.age * 2.2f + p.phase;
        p.pos.x += (p.vel.x + std::sin(swirl) * 0.035f) * dt;
        p.pos.y += p.vel.y * dt;
        p.pos.z += (p.vel.z + std::cos(swirl * 0.8f) * 0.035f) * dt;
    }
}

void SteamSystem::draw(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& tint) const {
    if (!enabled || particles.empty()) return;

    for (size_t i = 0; i < particles.size(); ++i) {
        const auto& p = particles[i];
        float t = p.age / p.life;
        float fadeIn = std::min(t / 0.22f, 1.0f);
        float fadeOut = std::max(1.0f - (t - 0.35f) / 0.65f, 0.0f);
        gpuData[i].pos = p.pos;
        gpuData[i].size = 0.11f + t * 0.26f;
        gpuData[i].alpha = fadeIn * fadeOut * 0.44f;
    }

    glBindBuffer(GL_ARRAY_BUFFER, instVbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, gpuData.size() * sizeof(InstanceData), gpuData.data());

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);

    shader.use();
    shader.setMat4("uView", view);
    shader.setMat4("uProj", proj);
    shader.setVec3("uSteamTint", tint);

    glBindVertexArray(vao);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)gpuData.size());
    glBindVertexArray(0);

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

SteamSystem::~SteamSystem() {
    if (vao) glDeleteVertexArrays(1, &vao);
    if (quadVbo) glDeleteBuffers(1, &quadVbo);
    if (instVbo) glDeleteBuffers(1, &instVbo);
}
