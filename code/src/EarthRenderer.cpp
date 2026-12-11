#include "EarthRenderer.h"
#include "Texture.h"

#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <cstdlib>

namespace {
float randR(float a, float b) { return a + (b - a) * ((float)std::rand() / (float)RAND_MAX); }
}

bool EarthRenderer::init() {
    if (!earthShader.load("shaders/earth.vert", "shaders/earth.frag")) return false;
    if (!haloShader.load("shaders/earth_halo.vert", "shaders/earth_halo.frag")) return false;
    if (!dustShader.load("shaders/steam.vert", "shaders/steam.frag")) return false;

    dayTex   = TextureLoader::load2D("resources/textures/moon_scene/earth_atmos_2048.jpg", true);
    specTex  = TextureLoader::load2D("resources/textures/moon_scene/earth_specular_2048.jpg", false);
    cloudTex = TextureLoader::load2D("resources/textures/moon_scene/earth_clouds_1024.png", false);
    nightTex = TextureLoader::load2D("resources/textures/moon_scene/earth_lights_2048.png", true);

    earthShader.use();
    earthShader.setInt("uEarthDay", 0);
    earthShader.setInt("uEarthSpec", 1);
    earthShader.setInt("uEarthClouds", 2);
    earthShader.setInt("uEarthNight", 3);

    // High-res 96x64 UV sphere for crisp giant Earth silhouette
    const int rings = 64, segs = 96;
    std::vector<float> verts;
    std::vector<unsigned> idx;
    verts.reserve((rings + 1) * (segs + 1) * 8);
    for (int i = 0; i <= rings; ++i) {
        float v = (float)i / (float)rings;
        float th = v * 3.14159265f;
        float st = std::sin(th), ct = std::cos(th);
        for (int j = 0; j <= segs; ++j) {
            float u = (float)j / (float)segs;
            float ph = u * 6.28318530f;
            float nx = st * std::cos(ph), ny = ct, nz = st * std::sin(ph);
            verts.insert(verts.end(), {nx, ny, nz, nx, ny, nz, u, v});
        }
    }
    int stride = segs + 1;
    for (int i = 0; i < rings; ++i) {
        for (int j = 0; j < segs; ++j) {
            unsigned a = i * stride + j;
            unsigned b = a + stride;
            unsigned c = b + 1;
            unsigned d = a + 1;
            idx.insert(idx.end(), {a, c, b, a, d, c});
        }
    }
    sphereIndices = (GLsizei)idx.size();

    glGenVertexArrays(1, &sphereVao);
    glGenBuffers(1, &sphereVbo);
    glGenBuffers(1, &sphereEbo);
    glBindVertexArray(sphereVao);
    glBindBuffer(GL_ARRAY_BUFFER, sphereVbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sphereEbo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(unsigned), idx.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glBindVertexArray(0);

    // Floating lunar stardust & gentle glowing cyber-memory sparks
    const int kDust = 90;
    dust.resize(kDust);
    dustGpu.resize(kDust);
    for (int i = 0; i < kDust; ++i) {
        dust[i].base = {randR(-4.2f, 4.2f), randR(0.05f, 2.8f), randR(-4.0f, 2.4f)};
        dust[i].phase = randR(0.0f, 6.28318f);
        dust[i].speed = randR(0.25f, 0.75f);
        dust[i].size = randR(0.012f, 0.032f);
    }

    static const float kQuad[] = {
        -0.5f, -0.5f,  0.5f, -0.5f,  0.5f, 0.5f,
        -0.5f, -0.5f,  0.5f,  0.5f, -0.5f, 0.5f
    };
    glGenVertexArrays(1, &dustVao);
    glGenBuffers(1, &dustQuadVbo);
    glGenBuffers(1, &dustInstVbo);
    glBindVertexArray(dustVao);
    glBindBuffer(GL_ARRAY_BUFFER, dustQuadVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kQuad), kQuad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glBindBuffer(GL_ARRAY_BUFFER, dustInstVbo);
    glBufferData(GL_ARRAY_BUFFER, kDust * sizeof(DustGpu), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(DustGpu), (void*)offsetof(DustGpu, pos));
    glVertexAttribDivisor(1, 1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(DustGpu), (void*)offsetof(DustGpu, size));
    glVertexAttribDivisor(2, 1);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(DustGpu), (void*)offsetof(DustGpu, alpha));
    glVertexAttribDivisor(3, 1);
    glBindVertexArray(0);

    return true;
}

void EarthRenderer::update(float dt, float elapsed) {
    earthAngle += dt * earthSpinSpeed;
    cloudOffset = std::fmod(cloudOffset + dt * cloudDriftSpeed, 1.0f);
    curTime = elapsed;
}

void EarthRenderer::draw(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
                         const glm::vec3& earthSunDir, int moodPreset, float bloomThreshold) const {
    // Iconic giant Earth rising right behind David & Lucy's silhouettes!
    const glm::vec3 earthPos(0.0f, 10.2f, -31.0f);
    const float earthRadius = 15.2f;

    glm::vec3 atmoColor = (moodPreset == 0) ? glm::vec3(0.20f, 0.72f, 1.35f)   // Iconic electric sapphire-cyan
                        : (moodPreset == 1) ? glm::vec3(0.85f, 0.36f, 0.95f)   // Edgerunners BD magenta-cyan dream
                                            : glm::vec3(0.18f, 0.56f, 1.25f);  // Eclipse sapphire ring
    glm::vec3 termTint  = (moodPreset == 1) ? glm::vec3(1.15f, 0.42f, 0.25f) : glm::vec3(0.95f, 0.52f, 0.24f);
    float nightBoost    = (moodPreset == 2) ? 2.40f : 1.35f;

    // 1. Solid Giant Earth Sphere (writes depth cleanly so lunar terrain & characters stay in front)
    glm::mat4 earthModel = glm::translate(glm::mat4(1.0f), earthPos) *
                           glm::rotate(glm::mat4(1.0f), glm::radians(21.0f), glm::vec3(0, 0, 1)) *
                           glm::rotate(glm::mat4(1.0f), earthAngle, glm::vec3(0, 1, 0)) *
                           glm::scale(glm::mat4(1.0f), glm::vec3(earthRadius));

    earthShader.use();
    earthShader.setMat4("uModel", earthModel);
    earthShader.setMat4("uView", view);
    earthShader.setMat4("uProj", proj);
    earthShader.setVec3("uViewPos", camPos);
    earthShader.setVec3("uSunDir", glm::normalize(earthSunDir));
    earthShader.setVec3("uAtmoColor", atmoColor);
    earthShader.setVec3("uTerminatorTint", termTint);
    earthShader.setFloat("uCloudOffset", cloudOffset);
    earthShader.setFloat("uNightBoost", nightBoost);
    earthShader.setFloat("uBloomThreshold", bloomThreshold);

    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, dayTex);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, specTex);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, cloudTex);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, nightTex);

    glBindVertexArray(sphereVao);
    glDrawElements(GL_TRIANGLES, sphereIndices, GL_UNSIGNED_INT, nullptr);

    // 2. Outer Rayleigh Atmospheric Halo Shell (back-face additive glow radiating into space)
    glm::mat4 haloModel = glm::translate(glm::mat4(1.0f), earthPos) *
                          glm::scale(glm::mat4(1.0f), glm::vec3(earthRadius * 1.075f));
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDepthMask(GL_FALSE);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT);

    haloShader.use();
    haloShader.setMat4("uModel", haloModel);
    haloShader.setMat4("uView", view);
    haloShader.setMat4("uProj", proj);
    haloShader.setVec3("uViewPos", camPos);
    haloShader.setVec3("uSunDir", glm::normalize(earthSunDir));
    haloShader.setVec3("uAtmoColor", atmoColor);
    glDrawElements(GL_TRIANGLES, sphereIndices, GL_UNSIGNED_INT, nullptr);

    glCullFace(GL_BACK);
    glDisable(GL_CULL_FACE);
    glBindVertexArray(0);

    // 3. Drifting Lunar Stardust & Luminous Memory Motes
    if (enableStardust && !dust.empty()) {
        for (size_t i = 0; i < dust.size(); ++i) {
            const auto& d = dust[i];
            float t = curTime * d.speed + d.phase;
            dustGpu[i].pos = d.base + glm::vec3(std::sin(t * 0.65f) * 0.18f,
                                                std::sin(t * 0.45f + 0.8f) * 0.14f,
                                                std::cos(t * 0.55f) * 0.18f);
            dustGpu[i].size = d.size;
            float twinkle = 0.25f + 0.75f * std::pow(0.5f + 0.5f * std::sin(t * 2.4f), 2.0f);
            dustGpu[i].alpha = twinkle * 0.55f;
        }
        glBindBuffer(GL_ARRAY_BUFFER, dustInstVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, dustGpu.size() * sizeof(DustGpu), dustGpu.data());

        glm::vec3 dustTint = (moodPreset == 1) ? glm::vec3(1.00f, 0.58f, 0.92f) : glm::vec3(0.62f, 0.88f, 1.00f);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        dustShader.use();
        dustShader.setMat4("uView", view);
        dustShader.setMat4("uProj", proj);
        dustShader.setVec3("uSteamTint", dustTint);
        glBindVertexArray(dustVao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)dustGpu.size());
        glBindVertexArray(0);
    }

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}
