#pragma once
#include "EmberSystem.h"
#include "IScene.h"
#include "Model.h"
#include "SplinePath.h"

#include <string>
#include <vector>

class CourtyardScene final : public IScene {
public:
    const char* name() const override { return "Twilight Courtyard"; }
    bool init() override;
    void update(float dt, float elapsedTime) override;
    void drawOpaque(const Shader& shader, bool bindMaterials) const override;
    void drawForward(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
                     const EnvironmentLighting& env, const RenderSettings& cfg) const override;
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
    Animator foxAnimator;
    EmberSystem emberSys;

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

    // Fox spline patrol & animation crossfade (T13)
    SplinePath foxPath;
    std::vector<float> foxStopDists;
    glm::mat4 foxBaseNorm{1.0f};
    glm::vec3 foxPos{0.0f, 0.0f, 5.05f};
    float foxYaw = 90.0f;
    float foxDist = 0.0f;
    float foxWalkSpeed = 0.85f;
    float foxPauseTimer = 0.0f;
    float foxCrossfadeSec = 0.30f;
    int lastStopIdx = -1;
    bool foxAutoPatrol = true;
    int foxManualClip = 1;  // 0=Survey, 1=Walk, 2=Run
};
