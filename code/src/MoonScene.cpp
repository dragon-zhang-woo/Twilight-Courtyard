#include "MoonScene.h"
#include "Shader.h"

#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <filesystem>
#include <iostream>

bool MoonScene::init() {
    if (!earthRenderer.init()) return false;
    if (!moonTerrain.load("resources/models/moon/moon_terrain.obj")) return false;
    if (!moonPlaque.load("resources/models/moon/moon_plaque.obj")) return false;
    if (!davidModel.load("resources/models/moon/david.glb")) return false;
    if (!lucyModel.load("resources/models/moon/lucy.glb")) return false;

    davidAnim.bind(&davidModel);
    lucyAnim.bind(&lucyModel);

    reloadCustomModels();
    return true;
}

bool MoonScene::reloadCustomModels() {
    namespace fs = std::filesystem;
    hasCustomCouple = false;
    hasCustomSplit = false;

    const std::string dir = "resources/models/moon/custom/";
    const std::string couplePath = dir + "couple_hq.glb";
    const std::string davidPath  = dir + "david_hq.glb";
    const std::string lucyPath   = dir + "lucy_hq.glb";

    if (fs::exists(davidPath) && fs::exists(lucyPath)) {
        if (customDavidModel.load(davidPath) && customLucyModel.load(lucyPath)) {
            hasCustomSplit = true;
            if (customDavidModel.hasSkeleton) customDavidAnim.bind(&customDavidModel);
            if (customLucyModel.hasSkeleton) customLucyAnim.bind(&customLucyModel);
            customStatus = "Loaded HQ Split: david_hq.glb + lucy_hq.glb";
            std::cout << "[MoonScene] " << customStatus << "\n";
            return true;
        }
    }
    if (fs::exists(couplePath)) {
        if (customCoupleModel.load(couplePath)) {
            hasCustomCouple = true;
            if (customCoupleModel.hasSkeleton) customCoupleAnim.bind(&customCoupleModel);
            customStatus = "Loaded HQ Couple: couple_hq.glb";
            std::cout << "[MoonScene] " << customStatus << "\n";
            return true;
        }
    }
    customStatus = "Built-in v1 (put david_hq.glb+lucy_hq.glb or couple_hq.glb in custom/)";
    return false;
}

void MoonScene::update(float dt, float elapsedTime) {
    earthRenderer.update(dt, elapsedTime);

    auto tick = [&](Animator& a) {
        a.paused = animPaused;
        a.speed = animSpeed;
        a.update(dt);
    };
    tick(davidAnim);
    tick(lucyAnim);
    if (hasCustomSplit) {
        if (customDavidModel.hasSkeleton) tick(customDavidAnim);
        if (customLucyModel.hasSkeleton) tick(customLucyAnim);
    }
    if (hasCustomCouple && customCoupleModel.hasSkeleton) {
        tick(customCoupleAnim);
    }
}

void MoonScene::drawOpaque(const Shader& shader, bool bindMaterials) const {
    shader.setInt("uUseSkinning", 0);
    glm::mat4 terrainXform = showCollectorPlaque
        ? glm::mat4(1.0f)
        : glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.34f, 0.0f));
    moonTerrain.draw(shader, terrainXform, bindMaterials);

    if (showCollectorPlaque) {
        moonPlaque.draw(shader, glm::mat4(1.0f), bindMaterials);
    }

    // Mode A: High-detail split custom models (david_hq.glb + lucy_hq.glb)
    if (useCustomModels && hasCustomSplit) {
        float halfX = customSpacing * 0.5f;
        glm::mat4 dWorld = glm::translate(glm::mat4(1.0f), glm::vec3(-halfX, customYOffset, 0.00f)) *
                           glm::rotate(glm::mat4(1.0f), glm::radians(customYawDeg - 4.0f), glm::vec3(0, 1, 0)) *
                           customDavidModel.normalizedGroundMatrix(0.98f * customScale);
        if (customDavidModel.hasSkeleton) {
            shader.setInt("uUseSkinning", 1);
            shader.setMat4Array("uBoneMatrices", customDavidAnim.boneMatrices().data(), MAX_BONES);
        } else {
            shader.setInt("uUseSkinning", 0);
        }
        customDavidModel.draw(shader, dWorld, bindMaterials);

        glm::mat4 lWorld = glm::translate(glm::mat4(1.0f), glm::vec3(halfX, customYOffset, 0.02f)) *
                           glm::rotate(glm::mat4(1.0f), glm::radians(customYawDeg + 5.0f), glm::vec3(0, 1, 0)) *
                           customLucyModel.normalizedGroundMatrix(0.84f * customScale);
        if (customLucyModel.hasSkeleton) {
            shader.setInt("uUseSkinning", 1);
            shader.setMat4Array("uBoneMatrices", customLucyAnim.boneMatrices().data(), MAX_BONES);
        } else {
            shader.setInt("uUseSkinning", 0);
        }
        customLucyModel.draw(shader, lWorld, bindMaterials);
        shader.setInt("uUseSkinning", 0);
        return;
    }

    // Mode B: High-detail combined couple statue (couple_hq.glb)
    if (useCustomModels && hasCustomCouple) {
        glm::mat4 cWorld = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, customYOffset, -0.07f)) *
                           glm::rotate(glm::mat4(1.0f), glm::radians(customYawDeg), glm::vec3(0, 1, 0)) *
                           customCoupleModel.normalizedGroundMatrix(0.96f * customScale);
        if (customCoupleModel.hasSkeleton) {
            shader.setInt("uUseSkinning", 1);
            shader.setMat4Array("uBoneMatrices", customCoupleAnim.boneMatrices().data(), MAX_BONES);
        } else {
            shader.setInt("uUseSkinning", 0);
        }
        customCoupleModel.draw(shader, cWorld, bindMaterials);
        shader.setInt("uUseSkinning", 0);
        return;
    }

    // Mode C: Built-in v1 rigged characters (always preserved!)
    shader.setInt("uUseSkinning", 1);
    shader.setMat4Array("uBoneMatrices", davidAnim.boneMatrices().data(), MAX_BONES);
    glm::mat4 davidWorld = glm::translate(glm::mat4(1.0f), glm::vec3(-0.39f, 0.0f, 0.00f)) *
                           glm::rotate(glm::mat4(1.0f), glm::radians(-4.0f), glm::vec3(0, 1, 0));
    davidModel.draw(shader, davidWorld, bindMaterials);

    shader.setMat4Array("uBoneMatrices", lucyAnim.boneMatrices().data(), MAX_BONES);
    glm::mat4 lucyWorld = glm::translate(glm::mat4(1.0f), glm::vec3(0.36f, 0.0f, 0.02f)) *
                          glm::rotate(glm::mat4(1.0f), glm::radians(5.0f), glm::vec3(0, 1, 0));
    lucyModel.draw(shader, lucyWorld, bindMaterials);

    shader.setInt("uUseSkinning", 0);
}

glm::vec3 MoonScene::earthSunDirection(int moodPreset) const {
    if (moodPreset == 0) {
        return glm::normalize(glm::vec3(0.45f, -0.25f, 0.86f));
    } else if (moodPreset == 1) {
        return glm::normalize(glm::vec3(0.86f, 0.14f, 0.48f));
    } else {
        return glm::normalize(glm::vec3(0.38f, 0.22f, -0.90f));
    }
}

void MoonScene::drawForward(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
                            int moodPreset, float bloomThreshold) const {
    earthRenderer.draw(view, proj, camPos, earthSunDirection(moodPreset), moodPreset, bloomThreshold);
}

EnvironmentLighting MoonScene::buildEnvironment(int moodPreset) const {
    EnvironmentLighting env;
    if (moodPreset == 0) {
        env.sunDir = glm::normalize(glm::vec3(-0.72f, 0.48f, -0.50f));
        env.sunColor = glm::vec3(0.95f, 0.96f, 1.00f);
        env.sunIntensity = 1.95f;
        env.skyAmbient = glm::vec3(0.11f, 0.25f, 0.44f);
        env.groundAmbient = glm::vec3(0.03f, 0.05f, 0.08f);
        env.ambientIntensity = 0.36f;
        env.emissiveScale = 1.10f;
    } else if (moodPreset == 1) {
        env.sunDir = glm::normalize(glm::vec3(-0.65f, 0.44f, -0.62f));
        env.sunColor = glm::vec3(1.00f, 0.72f, 0.50f);
        env.sunIntensity = 2.15f;
        env.skyAmbient = glm::vec3(0.34f, 0.14f, 0.38f);
        env.groundAmbient = glm::vec3(0.08f, 0.04f, 0.10f);
        env.ambientIntensity = 0.38f;
        env.emissiveScale = 1.35f;
    } else {
        env.sunDir = glm::normalize(glm::vec3(-0.48f, 0.46f, -0.74f));
        env.sunColor = glm::vec3(0.45f, 0.65f, 1.00f);
        env.sunIntensity = 1.15f;
        env.skyAmbient = glm::vec3(0.08f, 0.16f, 0.34f);
        env.groundAmbient = glm::vec3(0.02f, 0.04f, 0.07f);
        env.ambientIntensity = 0.28f;
        env.emissiveScale = 1.50f;
    }
    return env;
}

std::vector<PointLight> MoonScene::buildPointLights(int moodPreset, float t) const {
    const float pulse = 0.94f + 0.06f * std::sin(t * 2.2f);
    std::vector<PointLight> lights;

    glm::vec3 earthshine = (moodPreset == 1) ? glm::vec3(0.95f, 0.48f, 0.92f) : glm::vec3(0.28f, 0.74f, 1.00f);
    float esInt = (moodPreset == 2) ? 2.4f : 3.2f;

    // 1-3. Dramatic Sapphire Earthshine Rim Lights from the giant Earth in front (-Z)
    lights.push_back({{-1.35f, 1.55f, -2.10f}, earthshine, esInt, 7.5f});
    lights.push_back({{ 0.00f, 1.95f, -2.40f}, earthshine, esInt * 1.15f, 8.5f});
    lights.push_back({{ 1.35f, 1.55f, -2.10f}, earthshine, esInt, 7.5f});

    // Dedicated soft front portrait Earthshine fill lights so orbiting 360 deg to the front
    // clearly illuminates David & Lucy's anime faces, glossy eyes, and front outfits!
    glm::vec3 faceFill = (moodPreset == 1) ? glm::vec3(1.00f, 0.78f, 0.90f) : glm::vec3(0.82f, 0.92f, 1.00f);
    lights.push_back({{-0.38f, 0.78f, -1.15f}, faceFill, 1.35f, 3.6f});
    lights.push_back({{ 0.42f, 0.74f, -1.15f}, faceFill, 1.35f, 3.6f});

    glm::vec3 backFill = (moodPreset == 1) ? glm::vec3(1.00f, 0.80f, 0.68f) : glm::vec3(0.86f, 0.93f, 1.00f);
    lights.push_back({{-0.75f, 1.45f,  1.65f}, backFill, 0.92f, 4.4f});
    lights.push_back({{ 0.75f, 1.45f,  1.65f}, backFill, 0.92f, 4.4f});

    lights.push_back({{ 0.00f, 0.12f,  1.45f}, {0.62f, 0.82f, 1.00f}, 0.50f, 2.8f});

    if (showCollectorPlaque) {
        for (float nx : {-0.75f, 0.0f, 0.75f}) {
            lights.push_back({{nx, -0.22f, 0.68f}, {0.18f, 1.00f, 0.46f}, 0.36f * pulse, 1.6f});
        }
    }

    lights.push_back({{ 0.0f, 2.8f, -8.5f}, earthshine, 3.8f, 14.0f});
    return lights;
}
