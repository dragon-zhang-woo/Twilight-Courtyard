#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include "core/Shader.h"
#include <vector>

// Cozy atmospheric effects for the kitchen window:
//  - Soft additive volumetric sunbeam shafts pouring through the window panes
//  - Sparkling warm dust motes drifting lazily in the sunbeam
class AtmosphereFX {
public:
    ~AtmosphereFX();
    bool init(int dustCount = 70);
    void update(float dt, float elapsed);
    void draw(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
              const glm::vec3& sunDir, const glm::vec3& sunColor, int timePreset) const;

private:
    struct Mote {
        glm::vec3 basePos{0.0f};
        float phase = 0.0f;
        float speed = 0.5f;
        float size = 0.02f;
    };
    struct MoteGpu {
        glm::vec3 pos;
        float size;
        float alpha;
    };

    GLuint beamVao = 0, beamVbo = 0;
    Shader beamShader;

    std::vector<Mote> motes;
    mutable std::vector<MoteGpu> moteGpu;
    GLuint moteVao = 0, moteQuadVbo = 0, moteInstVbo = 0;
    Shader moteShader;
    float curTime = 0.0f;
};
