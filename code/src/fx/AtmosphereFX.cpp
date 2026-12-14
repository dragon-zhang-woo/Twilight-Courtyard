#include "fx/AtmosphereFX.h"

#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <cstdlib>

namespace {
float randRange(float a, float b) { return a + (b - a) * ((float)std::rand() / (float)RAND_MAX); }
}

bool AtmosphereFX::init(int dustCount) {
    if (!beamShader.load("shaders/sunbeam.vert", "shaders/sunbeam.frag")) return false;
    if (!moteShader.load("shaders/steam.vert", "shaders/steam.frag")) return false;

    // Unit sunbeam ribbon: X in [0, 1] (along beam), Y in [-0.5, 0.5] (beam width), Z = 0
    static const float kBeamVerts[] = {
        0.0f, -0.5f, 0.0f,  0.0f, 0.0f,
        1.0f, -0.5f, 0.0f,  1.0f, 0.0f,
        1.0f,  0.5f, 0.0f,  1.0f, 1.0f,
        0.0f, -0.5f, 0.0f,  0.0f, 0.0f,
        1.0f,  0.5f, 0.0f,  1.0f, 1.0f,
        0.0f,  0.5f, 0.0f,  0.0f, 1.0f,
    };
    glGenVertexArrays(1, &beamVao);
    glGenBuffers(1, &beamVbo);
    glBindVertexArray(beamVao);
    glBindBuffer(GL_ARRAY_BUFFER, beamVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kBeamVerts), kBeamVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glBindVertexArray(0);

    // Floating sunlit dust motes inside the window sunbeam volume
    motes.resize(dustCount);
    moteGpu.resize(dustCount);
    for (int i = 0; i < dustCount; ++i) {
        motes[i].basePos = {randRange(-2.95f, 0.65f), randRange(0.55f, 2.35f), randRange(-1.15f, 1.45f)};
        motes[i].phase = randRange(0.0f, 6.28318f);
        motes[i].speed = randRange(0.35f, 0.95f);
        motes[i].size = randRange(0.014f, 0.028f);
    }

    static const float kQuad[] = {
        -0.5f, -0.5f,  0.5f, -0.5f,  0.5f, 0.5f,
        -0.5f, -0.5f,  0.5f,  0.5f, -0.5f, 0.5f
    };
    glGenVertexArrays(1, &moteVao);
    glGenBuffers(1, &moteQuadVbo);
    glGenBuffers(1, &moteInstVbo);
    glBindVertexArray(moteVao);
    glBindBuffer(GL_ARRAY_BUFFER, moteQuadVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kQuad), kQuad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    glBindBuffer(GL_ARRAY_BUFFER, moteInstVbo);
    glBufferData(GL_ARRAY_BUFFER, dustCount * sizeof(MoteGpu), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(MoteGpu), (void*)offsetof(MoteGpu, pos));
    glVertexAttribDivisor(1, 1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(MoteGpu), (void*)offsetof(MoteGpu, size));
    glVertexAttribDivisor(2, 1);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(MoteGpu), (void*)offsetof(MoteGpu, alpha));
    glVertexAttribDivisor(3, 1);
    glBindVertexArray(0);

    return true;
}

void AtmosphereFX::update(float dt, float elapsed) {
    (void)dt;
    curTime = elapsed;
}

void AtmosphereFX::draw(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
                        const glm::vec3& sunDir, const glm::vec3& sunColor, int timePreset) const {
    // Only draw sunbeams and sunlit dust motes during Sunset (0) and Morning (1)
    if (timePreset == 2) return;

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);  // Pure soft additive light shafts
    glDepthMask(GL_FALSE);

    // 1. Volumetric window sunbeam ribbons aligned along -sunDir (from window into room)
    glm::vec3 rayDir = glm::normalize(-sunDir);
    glm::vec3 upRef(0.0f, 1.0f, 0.0f);
    glm::vec3 side = glm::normalize(glm::cross(rayDir, upRef));
    glm::vec3 orthoUp = glm::normalize(glm::cross(side, rayDir));

    const float beamLen = (timePreset == 0) ? 4.4f : 3.6f;
    const float intensity = (timePreset == 0) ? 0.095f : 0.065f;
    glm::vec3 beamCol = (timePreset == 0) ? glm::vec3(1.0f, 0.72f, 0.36f) : glm::vec3(1.0f, 0.96f, 0.85f);

    beamShader.use();
    beamShader.setMat4("uView", view);
    beamShader.setMat4("uProj", proj);
    beamShader.setVec3("uViewPos", camPos);
    beamShader.setVec3("uBeamColor", beamCol);
    beamShader.setFloat("uBeamIntensity", intensity);

    glBindVertexArray(beamVao);
    // 2 crossed light-shaft layers per window pane (upper-left & upper-right panes)
    const glm::vec3 paneStarts[4] = {
        {-3.14f, 2.15f, -0.64f},
        {-3.14f, 2.15f,  0.54f},
        {-3.14f, 1.48f, -0.64f},
        {-3.14f, 1.48f,  0.54f},
    };
    for (int i = 0; i < 4; ++i) {
        for (int cross = 0; cross < 2; ++cross) {
            glm::vec3 widthAxis = (cross == 0) ? side : orthoUp;
            glm::vec3 normalAxis = glm::normalize(glm::cross(rayDir, widthAxis));
            float width = (cross == 0) ? 0.95f : 0.62f;
            glm::mat4 m(1.0f);
            m[0] = glm::vec4(rayDir * beamLen, 0.0f);
            m[1] = glm::vec4(widthAxis * width, 0.0f);
            m[2] = glm::vec4(normalAxis, 0.0f);
            m[3] = glm::vec4(paneStarts[i], 1.0f);
            beamShader.setMat4("uModel", m);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
    }
    glBindVertexArray(0);

    // 2. Sparkling golden dust motes floating in the sunlit kitchen air
    const float moteGlow = (timePreset == 0) ? 0.55f : 0.38f;
    for (size_t i = 0; i < motes.size(); ++i) {
        const auto& m = motes[i];
        float t = curTime * m.speed + m.phase;
        moteGpu[i].pos = m.basePos + glm::vec3(std::sin(t * 0.7f) * 0.14f,
                                               std::cos(t * 0.5f) * 0.10f,
                                               std::sin(t * 0.6f + 1.1f) * 0.14f);
        moteGpu[i].size = m.size;
        moteGpu[i].alpha = (0.35f + 0.65f * (0.5f + 0.5f * std::sin(t * 2.1f))) * moteGlow;
    }

    glBindBuffer(GL_ARRAY_BUFFER, moteInstVbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, moteGpu.size() * sizeof(MoteGpu), moteGpu.data());

    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    moteShader.use();
    moteShader.setMat4("uView", view);
    moteShader.setMat4("uProj", proj);
    moteShader.setVec3("uSteamTint", sunColor * 1.15f);

    glBindVertexArray(moteVao);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)moteGpu.size());
    glBindVertexArray(0);

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

AtmosphereFX::~AtmosphereFX() {
    if (beamVao) glDeleteVertexArrays(1, &beamVao);
    if (beamVbo) glDeleteBuffers(1, &beamVbo);
    if (moteVao) glDeleteVertexArrays(1, &moteVao);
    if (moteQuadVbo) glDeleteBuffers(1, &moteQuadVbo);
    if (moteInstVbo) glDeleteBuffers(1, &moteInstVbo);
}
