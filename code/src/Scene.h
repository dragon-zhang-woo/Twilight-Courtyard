#pragma once
#include "AtmosphereFX.h"
#include "Model.h"
#include "Renderer.h"
#include "Skybox.h"
#include "SteamSystem.h"

#include <glm/glm.hpp>
#include <string>
#include <vector>

struct StaticInstance {
    const Model* model = nullptr;
    glm::mat4 transform{1.0f};
    std::string label;
};

class CozyKitchenScene {
public:
    bool init();
    void update(float dt, float elapsedTime);
    void draw(const Shader& shader, bool bindMaterials) const;

    EnvironmentLighting buildEnvironment(int timePreset) const;
    std::vector<PointLight> buildPointLights(int timePreset, float elapsedTime) const;

    const Skybox& skybox() const { return sky; }
    const SteamSystem& steam() const { return steamSys; }
    const AtmosphereFX& atmosphere() const { return atmoFx; }
    Animator& foxAnimator() { return animator; }
    const Animator& foxAnimator() const { return animator; }

    bool foxAutoPatrol = true;
    int foxManualClip = 1;  // 0=Survey, 1=Walk, 2=Run
    glm::vec3 foxWorldPos() const { return foxPos; }

private:
    Model kitchenModel;
    Model avocadoModel;
    Model bottleModel;
    Model fishModel;
    Model chairModel;
    Model foxModel;

    std::vector<StaticInstance> statics;
    Animator animator;
    Skybox sky;
    SteamSystem steamSys;
    AtmosphereFX atmoFx;

    // Fox patrol state
    glm::vec3 foxPos{0.35f, 0.008f, 2.05f};
    float foxYaw = 0.0f;
    int patrolIndex = 0;
    float pauseTimer = 0.0f;
    glm::mat4 foxBaseNorm{1.0f};
};
