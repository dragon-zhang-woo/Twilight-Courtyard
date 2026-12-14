#pragma once
#include "scene/SceneBounds.h"
#include "fx/AtmosphereFX.h"
#include "scene/AnimationControls.h"
#include "render/Renderer.h"
#include "scene/IScene.h"
#include "fx/SteamSystem.h"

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
    const module5::FreeFlyBounds* freeFlyBounds() const override {
        static const auto bounds = SceneBounds::kitchen();
        return &bounds;
    }
    glm::vec3 freeFlySpawn() const override { return SceneBounds::kitchenSpawn; }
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
    Model kitchenModel;
    Model avocadoModel;
    Model bottleModel;
    Model fishModel;
    Model chairModel;
    Model foxModel;

    std::vector<StaticInstance> statics;
    AnimationControls fox;
    SteamSystem steamSys;
    AtmosphereFX atmoFx;

    // Fox patrol state
    glm::vec3 foxPos{0.35f, 0.008f, 2.05f};
    float foxYaw = 0.0f;
    int patrolIndex = 0;
    float pauseTimer = 0.0f;
    glm::mat4 foxBaseNorm{1.0f};
};
