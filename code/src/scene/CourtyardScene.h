#pragma once
#include "scene/SceneBounds.h"
#include <memory>
#include "fx/EmberSystem.h"
#include "fx/FountainWater.h"
#include "scene/IScene.h"
#include "scene/AnimationControls.h"
#include "scene/FoxPatrol.h"
#include "fx/StainedGlassDome.h"

#include <string>
#include <vector>

class CourtyardScene final : public IScene {
public:
    const module5::FreeFlyBounds* freeFlyBounds() const override {
        static const auto bounds = SceneBounds::courtyard();
        return &bounds;
    }
    glm::vec3 freeFlySpawn() const override { return SceneBounds::courtyardSpawn; }
    const char* name() const override { return "Twilight Courtyard"; }
    bool init() override;
    void update(float dt, float elapsedTime) override;
    void drawOpaque(const Shader& shader, bool bindMaterials) const override;
    void drawForward(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
                     const EnvironmentLighting& env, const RenderSettings& cfg, const ForwardLight&) const override;
    EnvironmentLighting environment(int preset) const override;
    std::vector<PointLight> pointLights(int preset, float elapsedTime) const override;
    void setTimePreset(int preset, bool instant = false) override;
    Views cameraPresets() const override;
    void onGui(RenderSettings& cfg) override;
    std::optional<ShadowFit> shadowBounds() const override {
        return ShadowFit{architecture.boundsMin, architecture.boundsMax};
    }

private:
    struct LampRig {
        std::string name;
        glm::vec3 basePos{0.0f};
        glm::vec3 color{1.0f, 0.50f, 0.18f};
        float baseIntensity = 6.8f;
        float radius = 5.4f;
        float seed = 0.0f;
        bool hasLanternModel = true;
        glm::mat4 lanternTransform{1.0f};
        float currentFlicker = 1.0f;
    };

    EnvironmentLighting baseEnvironment(int preset) const;
    float presetLightScale(int preset) const;
    float currentLightScale() const;
    float evalFlicker(float t, float seed) const;

    Model architecture, layout;
    Model lanternModel, planterModel, fernModel;
    Model foxModel;
    AnimationControls hero;
    Model patrolModel;
    AnimationControls walker;
    FoxPatrol route;
    glm::mat4 patrolBase{1.f};
    bool patrolReady = false;
    bool showWalker = true;
    EmberSystem emberSys;
    FountainWater water;
    StainedGlassDome stainedGlass;
    Shader weatherProgram;
    std::unique_ptr<module5::CourtyardWeather> weather;

    Views views{};
    std::vector<LampRig> lamps;
    std::vector<glm::mat4> planterTransforms;
    std::vector<glm::mat4> fernTransforms;

    // Smooth day-night transition (T11)
    int prevPreset = 0;
    int targetPreset = 0;
    float presetBlend = 1.0f;
    float transitionDuration = 1.5f;
    EnvironmentLighting fromEnvSnapshot;
    float fromLightScale = 0.65f;
    float simElapsed = 0.0f;

    // Dynamic flame flicker controls (T12)
    bool enableFlicker = true;
    float flickerStrength = 1.0f;
    int selectedLamp = 0;

    // Seated hero Red Fox in-place grooming & smooth clip crossfade
    glm::mat4 foxBaseNorm{1.0f};
    glm::vec3 foxPos{-1.58f, 0.0f, 0.28f};
    float foxYaw = -132.0f;
    float foxCycleTimer = 1.50f;
};
