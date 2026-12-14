#include "fx/StainedGlassDome.h"

#include <cmath>
#include <vector>

namespace {
struct GlassVert {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
};
}  // namespace

bool StainedGlassDome::init() {
    if (!shader.load("shaders/stained_glass.vert", "shaders/stained_glass.frag")) return false;

    const float cx = 0.0f;
    const float cz = 1.80f;
    const float rDrum = 5.42f;
    const float rOculus = 2.10f;
    const float yDrumBase = 7.36f;
    const float yDrumTop  = 8.02f;
    const float yDomeBase = 8.26f;
    const float yOculus   = 11.45f;
    constexpr float kPi = 3.14159265358979323846f;

    const int nTheta = 64;  // 4 smooth sub-segments per each of the 16 dome bays
    const int nDomeRows = 20;

    std::vector<GlassVert> verts;
    std::vector<unsigned int> indices;

    auto pushGrid = [&](int rows, auto evalPoint) {
        const unsigned int baseIdx = (unsigned int)verts.size();
        for (int r = 0; r <= rows; ++r) {
            float v = (float)r / (float)rows;
            for (int c = 0; c <= nTheta; ++c) {
                float u = (float)c / (float)nTheta;
                verts.push_back(evalPoint(u, v));
            }
        }
        const int stride = nTheta + 1;
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < nTheta; ++c) {
                unsigned int a = baseIdx + r * stride + c;
                unsigned int b = a + 1;
                unsigned int d = a + stride;
                unsigned int e = d + 1;
                indices.push_back(a); indices.push_back(b); indices.push_back(e);
                indices.push_back(a); indices.push_back(e); indices.push_back(d);
            }
        }
    };

    // 1) Main 16-bay curved ogive stained-glass dome (leaves central 4.2m oculus open to the stars!)
    pushGrid(nDomeRows, [&](float u, float t) {
        float ang = 2.0f * kPi * u;
        float ca = std::cos(ang), sa = std::sin(ang);
        float cHalf = std::max(0.0f, std::cos(t * kPi * 0.5f));
        float sHalf = std::max(0.0f, std::sin(t * kPi * 0.5f));
        float r = rOculus + (rDrum - rOculus) * std::pow(cHalf, 0.88f);
        float y = yDomeBase + (yOculus - yDomeBase) * std::pow(sHalf, 0.92f);

        // Analytical tangent along profile for smooth inward-facing dome normal
        float dt = 0.01f;
        float t1 = std::min(1.0f, t + dt);
        float t0 = std::max(0.0f, t - dt);
        float r1 = rOculus + (rDrum - rOculus) * std::pow(std::max(0.0f, std::cos(t1 * kPi * 0.5f)), 0.88f);
        float y1 = yDomeBase + (yOculus - yDomeBase) * std::pow(std::max(0.0f, std::sin(t1 * kPi * 0.5f)), 0.92f);
        float r0 = rOculus + (rDrum - rOculus) * std::pow(std::max(0.0f, std::cos(t0 * kPi * 0.5f)), 0.88f);
        float y0 = yDomeBase + (yOculus - yDomeBase) * std::pow(std::max(0.0f, std::sin(t0 * kPi * 0.5f)), 0.92f);
        glm::vec3 dTheta(-sa, 0.0f, ca);
        glm::vec3 dT((r1 - r0) * ca, y1 - y0, (r1 - r0) * sa);
        glm::vec3 nrm = glm::normalize(glm::cross(dT, dTheta));
        return GlassVert{{cx + r * ca, y, cz + r * sa}, nrm, {u * 16.0f, t}};
    });

    // 2) Cylindrical clerestory drum stained-glass windows (UV.y in [-1, 0])
    pushGrid(4, [&](float u, float v) {
        float ang = 2.0f * kPi * u;
        float ca = std::cos(ang), sa = std::sin(ang);
        float y = yDrumBase + (yDrumTop - yDrumBase) * v;
        return GlassVert{{cx + (rDrum - 0.02f) * ca, y, cz + (rDrum - 0.02f) * sa},
                         {-ca, 0.0f, -sa},
                         {u * 16.0f, v - 1.0f}};
    });

    indexCount = (GLsizei)indices.size();
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ebo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(GlassVert), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(GlassVert), (void*)offsetof(GlassVert, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(GlassVert), (void*)offsetof(GlassVert, normal));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(GlassVert), (void*)offsetof(GlassVert, uv));
    glBindVertexArray(0);
    return true;
}

void StainedGlassDome::draw(const glm::mat4& vp, const glm::vec3& eye, const EnvironmentLighting& env,
                            const RenderSettings& cfg, const ForwardLight& light, float lampScale) const {
    if (!cfg.enableStainedGlass || indexCount == 0) return;

    shader.use();
    shader.setMat4("uVP", vp);
    shader.setVec3("uEye", eye);
    shader.setVec3("uSun", glm::normalize(env.sunDir));
    shader.setVec3("uSunRadiance", env.sunColor * env.sunIntensity * cfg.sunIntensityScale);
    shader.setVec3("uSkyAmbient", env.skyAmbient * env.ambientIntensity);
    shader.setFloat("uBlend", env.skyboxBlend);
    shader.setFloat("uLampScale", lampScale * cfg.indoorLightScale);
    shader.setFloat("uThreshold", cfg.bloomThreshold);
    shader.setFloat("uVibrancy", cfg.glassVibrancy);
    shader.setInt("uSkyA", 0);
    shader.setInt("uSkyB", 1);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, light.skyA);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_CUBE_MAP, light.skyB);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);

    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);

    glEnable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glActiveTexture(GL_TEXTURE0);
}

StainedGlassDome::~StainedGlassDome() {
    if (vao) glDeleteVertexArrays(1, &vao);
    if (vbo) glDeleteBuffers(1, &vbo);
    if (ebo) glDeleteBuffers(1, &ebo);
}
