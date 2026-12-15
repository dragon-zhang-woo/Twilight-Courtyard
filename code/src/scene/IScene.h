#pragma once
#include "core/FreeFlyBounds.h"
#include "render/Renderer.h"
#include <array>

struct CameraPreset {
    const char* name;
    glm::vec3 target;
    float dist;
    float yaw;
    float pitch;
    bool follow = false;
};

using Views = std::array<CameraPreset, 5>;


class IScene {
public:
    virtual const module5::FreeFlyBounds* freeFlyBounds() const { return nullptr; }
    virtual glm::vec3 freeFlySpawn() const { return {}; }
    virtual ~IScene() = default;
    virtual const char* name() const = 0;
    virtual bool init() = 0;
    virtual void update(float dt, float t) = 0;
    virtual void drawOpaque(const Shader&, bool bindMaterials) const = 0;
    virtual void drawForward(const glm::mat4&, const glm::mat4&, const glm::vec3&,
                             const EnvironmentLighting&, const RenderSettings&, const ForwardLight&) const {}
    virtual EnvironmentLighting environment(int preset) const = 0;
    virtual std::vector<PointLight> pointLights(int preset, float t) const = 0;
    virtual void setTimePreset(int /*preset*/, bool /*instant*/ = false) {}
    virtual std::optional<ShadowFit> shadowBounds() const { return std::nullopt; }
    virtual Views cameraPresets() const = 0;
    virtual void onGui(RenderSettings&) {}
};
