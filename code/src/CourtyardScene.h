#pragma once
#include "IScene.h"
#include "Model.h"

class CourtyardScene final : public IScene {
public:
    const char* name() const override { return "Twilight Courtyard"; }
    bool init() override;
    void update(float, float) override {}
    void drawOpaque(const Shader&, bool) const override;
    EnvironmentLighting environment(int preset) const override;
    std::vector<PointLight> pointLights(int preset, float) const override;
    Views cameraPresets() const override;
    std::optional<ShadowFit> shadowBounds() const override {
        return ShadowFit{architecture.boundsMin, architecture.boundsMax};
    }

private:
    Model architecture, layout;
    Model lanternModel, planterModel, fernModel;
    Views views{};
    std::vector<PointLight> lights;
    std::vector<glm::mat4> lanternTransforms;
    std::vector<glm::mat4> planterTransforms;
    std::vector<glm::mat4> fernTransforms;
};
