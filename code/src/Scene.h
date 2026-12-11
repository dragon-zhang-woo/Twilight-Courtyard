#pragma once
#include "AtmosphereFX.h"
#include "Model.h"
#include "Renderer.h"
#include "IScene.h"
#include "SteamSystem.h"

#include <glm/glm.hpp>
#include <string>
#include <vector>

struct StaticInstance {
    const Model* model = nullptr;
    glm::mat4 transform{1.0f};
    std::string label;
};

class CozyKitchenScene final : public IScene {
public:
    const char* name() const override { return "Cozy Kitchen"; }
    bool init() override;
    void update(float dt, float elapsedTime) override;
    void drawOpaque(const Shader&, bool) const override;
    void drawForward(const glm::mat4&, const glm::mat4&, const glm::vec3&,
                     const EnvironmentLighting&, const RenderSettings&, const ForwardLight&) const override;
    EnvironmentLighting environment(int timePreset) const override;
    std::vector<PointLight> pointLights(int timePreset, float elapsedTime) const override;
    Views cameraPresets() const override;
    void onGui(RenderSettings&) override;

private:
    bool foxAutoPatrol = true;
    int foxManualClip = 1;  // 0=Survey, 1=Walk, 2=Run
    Model kitchenModel;
    Model avocadoModel;
    Model bottleModel;
    Model fishModel;
    Model chairModel;
    Model foxModel;

    std::vector<StaticInstance> statics;
    Animator animator;
    SteamSystem steamSys;
    AtmosphereFX atmoFx;

    // Fox patrol state
    glm::vec3 foxPos{0.35f, 0.008f, 2.05f};
    float foxYaw = 0.0f;
    int patrolIndex = 0;
    float pauseTimer = 0.0f;
    glm::mat4 foxBaseNorm{1.0f};
};
