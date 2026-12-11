#pragma once
#include "EarthRenderer.h"
#include "Model.h"
#include "Renderer.h"

#include <glm/glm.hpp>
#include <string>
#include <vector>

class MoonScene {
public:
    bool init();
    bool reloadCustomModels();
    void update(float dt, float elapsedTime);
    void drawOpaque(const Shader& shader, bool bindMaterials) const;
    void drawForward(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
                     int moodPreset, float bloomThreshold) const;

    EnvironmentLighting buildEnvironment(int moodPreset) const;
    std::vector<PointLight> buildPointLights(int moodPreset, float elapsedTime) const;
    glm::vec3 earthSunDirection(int moodPreset) const;

    EarthRenderer& earth() { return earthRenderer; }
    Animator& davidAnimator() { return davidAnim; }
    Animator& lucyAnimator() { return lucyAnim; }
    void resetCustomAnims() {
        if (hasCustomCouple && customCoupleModel.hasSkeleton) customCoupleAnim.playClip(0, true);
        if (hasCustomSplit) {
            if (customDavidModel.hasSkeleton) customDavidAnim.playClip(0, true);
            if (customLucyModel.hasSkeleton) customLucyAnim.playClip(0, true);
        }
    }

    bool showCollectorPlaque = true;
    bool animPaused = false;
    float animSpeed = 1.0f;

    // High-detail custom model support (Route 1 drop-in, preserves built-in v1 models!)
    bool hasCustomCouple = false;
    bool hasCustomSplit = false;
    bool useCustomModels = true;
    float customYawDeg = 0.0f;      // Quick orientation fix for arbitrary exported GLBs
    float customScale = 1.0f;       // Fine scale tweak
    float customYOffset = 0.0f;     // Fine ground height tweak
    float customSpacing = 0.75f;    // Horizontal distance between David & Lucy in split mode
    std::string customStatus = "Built-in v1 (drop GLB into resources/models/moon/custom/)";

private:
    Model moonTerrain;
    Model moonPlaque;

    // Built-in v1 rigged characters (always preserved!)
    Model davidModel;
    Model lucyModel;
    Animator davidAnim;
    Animator lucyAnim;

    // Optional high-detail custom models (Route 1)
    Model customCoupleModel;
    Model customDavidModel;
    Model customLucyModel;
    Animator customCoupleAnim;
    Animator customDavidAnim;
    Animator customLucyAnim;

    EarthRenderer earthRenderer;
};
