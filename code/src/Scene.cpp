#include "Scene.h"
#include <imgui.h>
#include "Shader.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>

namespace {

glm::mat4 placeOnSurface(const Model& m, float targetHeight, const glm::vec3& pos, float yawDeg,
                         float pitchDeg = 0.0f, float rollDeg = 0.0f) {
    glm::mat4 world(1.0f);
    world = glm::translate(world, pos);
    if (std::abs(yawDeg) > 1e-4f) world = glm::rotate(world, glm::radians(yawDeg), glm::vec3(0, 1, 0));
    if (std::abs(pitchDeg) > 1e-4f) world = glm::rotate(world, glm::radians(pitchDeg), glm::vec3(1, 0, 0));
    if (std::abs(rollDeg) > 1e-4f) world = glm::rotate(world, glm::radians(rollDeg), glm::vec3(0, 0, 1));
    return world * m.normalizedGroundMatrix(targetHeight);
}

const std::vector<glm::vec3> kFoxWaypoints = {
    {-1.65f, 0.008f,  1.95f},
    { 0.55f, 0.008f,  2.15f},
    { 2.35f, 0.008f,  1.60f},
    { 2.20f, 0.008f, -0.75f},
    {-1.45f, 0.008f, -0.95f},
    {-1.80f, 0.008f,  0.45f},
};

}  // namespace

bool CozyKitchenScene::init() {
    // Steam rises from the copper soup pot on the front-left glowing burner (0.05, 1.07, -2.22)
    if (!steamSys.init(glm::vec3(0.05f, 1.07f, -2.22f), 56)) return false;
    if (!atmoFx.init(76)) return false;

    if (!kitchenModel.load("resources/models/kitchen/cozy_kitchen.obj")) return false;
    statics.push_back({&kitchenModel, glm::mat4(1.0f), "Cozy Kitchen Room"});

    // Khronos glTF 2.0 PBR props
    if (avocadoModel.load("resources/models/khronos/Avocado.glb")) {
        // Resting on the ceramic plate on the kitchen island (0.72, 0.878, 0.66)
        statics.push_back({&avocadoModel, placeOnSurface(avocadoModel, 0.115f, {0.72f, 0.878f, 0.66f}, 35.0f), "Avocado"});
    }
    if (bottleModel.load("resources/models/khronos/WaterBottle.glb")) {
        // PBR metallic/roughness bottle on the right side of the kitchen island
        statics.push_back({&bottleModel, placeOnSurface(bottleModel, 0.25f, {1.06f, 0.86f, 0.48f}, -25.0f), "WaterBottle"});
    }
    if (fishModel.load("resources/models/khronos/BarramundiFish.glb")) {
        // Lying flat on its side (roll = 90 deg) on the wooden cutting board (-2.72, 0.935, 0.96)
        glm::vec3 ext = fishModel.boundsMax - fishModel.boundsMin;
        float s = 0.36f / std::max(ext.z, 1e-4f);  // 36cm fish length along cutting board
        glm::vec3 c = 0.5f * (fishModel.boundsMin + fishModel.boundsMax);
        float halfThickness = 0.5f * ext.x * s;
        glm::mat4 fishWorld = glm::translate(glm::mat4(1.0f), {-2.72f, 0.935f + halfThickness, 0.96f}) *
                              glm::rotate(glm::mat4(1.0f), glm::radians(12.0f), glm::vec3(0, 1, 0)) *
                              glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(0, 0, 1)) *
                              glm::scale(glm::mat4(1.0f), glm::vec3(s)) *
                              glm::translate(glm::mat4(1.0f), -c);
        statics.push_back({&fishModel, fishWorld, "Fish"});
    }
    if (chairModel.load("resources/models/khronos/SheenChair.glb")) {
        // Two cozy fabric dining chairs neatly spaced in front of the island (no overlap)
        statics.push_back({&chairModel, placeOnSurface(chairModel, 0.78f, {-0.38f, 0.008f, 1.82f}, 172.0f), "Chair L"});
        statics.push_back({&chairModel, placeOnSurface(chairModel, 0.78f, { 0.76f, 0.008f, 1.82f}, 190.0f), "Chair R"});
    }

    // Skeletal animated kitchen companion (Khronos Fox.glb: Survey / Walk / Run)
    if (foxModel.load("resources/models/khronos/Fox.glb")) {
        animator.bind(&foxModel);
        if (animator.clipCount() > 1) animator.playClip(1, true);
        foxBaseNorm = foxModel.normalizedGroundMatrix(0.54f);
        // Start in open cozy foreground/right side so Fox is immediately visible in overview!
        foxPos = {1.95f, 0.008f, -0.55f};
        foxYaw = -125.0f;
        patrolIndex = 4;
    }

    return true;
}

void CozyKitchenScene::update(float dt, float elapsedTime) {
    steamSys.update(dt);
    atmoFx.update(dt, elapsedTime);

    if (foxModel.hasSkeleton) {
        if (foxAutoPatrol && !animator.paused) {
            if (pauseTimer > 0.0f) {
                pauseTimer -= dt;
                if (animator.clipCount() > 0 && animator.currentClip() != 0) animator.playClip(0, true);
            } else {
                if (animator.clipCount() > 1 && animator.currentClip() != 1) animator.playClip(1, true);
                glm::vec3 target = kFoxWaypoints[patrolIndex];
                glm::vec3 delta = target - foxPos;
                delta.y = 0.0f;
                float dist = glm::length(delta);
                if (dist < 0.08f) {
                    patrolIndex = (patrolIndex + 1) % (int)kFoxWaypoints.size();
                    // Pause occasionally to sniff/survey the cozy kitchen
                    if (patrolIndex % 2 == 0) pauseTimer = 2.6f;
                } else {
                    glm::vec3 dir = delta / dist;
                    float moveStep = std::min(dist, 0.58f * dt * animator.speed);
                    foxPos += dir * moveStep;
                    // Fox.glb faces +Z in bind pose
                    float desiredYaw = glm::degrees(std::atan2(dir.x, dir.z));
                    float diff = desiredYaw - foxYaw;
                    while (diff > 180.0f) diff -= 360.0f;
                    while (diff < -180.0f) diff += 360.0f;
                    foxYaw += diff * std::min(1.0f, dt * 4.5f);
                }
            }
        } else {
            animator.playClip(foxManualClip, false);
        }
        animator.update(dt);
    }
}

void CozyKitchenScene::drawOpaque(const Shader& shader, bool bindMaterials) const {
    // Draw all static Assimp models
    shader.setInt("uUseSkinning", 0);
    for (const auto& inst : statics) {
        if (inst.model) inst.model->draw(shader, inst.transform, bindMaterials);
    }

    // Draw skeletal-animated Fox (both in Shadow Pass and G-Buffer Pass!)
    if (foxModel.hasSkeleton) {
        shader.setInt("uUseSkinning", 1);
        shader.setMat4Array("uBoneMatrices", animator.boneMatrices().data(), MAX_BONES);
        glm::mat4 foxWorld = glm::translate(glm::mat4(1.0f), foxPos) *
                             glm::rotate(glm::mat4(1.0f), glm::radians(foxYaw), glm::vec3(0, 1, 0)) *
                             foxBaseNorm;
        foxModel.draw(shader, foxWorld, bindMaterials);
        shader.setInt("uUseSkinning", 0);
    }
}

EnvironmentLighting CozyKitchenScene::environment(int timePreset) const {
    EnvironmentLighting env;
    if (timePreset == 0) {
        // Golden Sunset (default cozy mood!)
        // Sun shines diagonally through the left window (X = -3.2) into the kitchen
        env.sunDir = glm::normalize(glm::vec3(-0.82f, 0.36f, -0.44f));
        env.sunColor = glm::vec3(1.00f, 0.68f, 0.38f);
        env.sunIntensity = 3.6f;
        env.skyAmbient = glm::vec3(0.42f, 0.30f, 0.24f);
        env.groundAmbient = glm::vec3(0.24f, 0.16f, 0.12f);
        env.ambientIntensity = 0.45f;
        env.emissiveScale = 1.15f;
        env.steamTint = glm::vec3(1.00f, 0.90f, 0.78f);
    } else if (timePreset == 1) {
        // Fresh Sunny Morning
        env.sunDir = glm::normalize(glm::vec3(-0.74f, 0.56f, -0.36f));
        env.sunColor = glm::vec3(1.00f, 0.95f, 0.84f);
        env.sunIntensity = 4.2f;
        env.skyAmbient = glm::vec3(0.54f, 0.64f, 0.78f);
        env.groundAmbient = glm::vec3(0.32f, 0.26f, 0.20f);
        env.ambientIntensity = 0.62f;
        env.emissiveScale = 0.55f;
        env.steamTint = glm::vec3(0.96f, 0.97f, 1.00f);
    } else {
        // Cozy Night (warm pendants, stove fire & candle shine brightly!)
        env.sunDir = glm::normalize(glm::vec3(-0.68f, 0.46f, -0.56f));
        env.sunColor = glm::vec3(0.45f, 0.58f, 0.92f);
        env.sunIntensity = 0.75f;
        env.skyAmbient = glm::vec3(0.10f, 0.13f, 0.24f);
        env.groundAmbient = glm::vec3(0.12f, 0.08f, 0.06f);
        env.ambientIntensity = 0.28f;
        env.emissiveScale = 1.65f;
        env.steamTint = glm::vec3(1.00f, 0.86f, 0.68f);
    }
    return env;
}

std::vector<PointLight> CozyKitchenScene::pointLights(int timePreset, float t) const {
    // Indoor lights glow warmer and stronger at Sunset and Night
    const float lampScale = (timePreset == 1) ? 0.35f : (timePreset == 0 ? 1.05f : 1.55f);
    const float candleFlicker = 0.92f + 0.08f * std::sin(t * 7.3f) * std::cos(t * 11.1f);
    const float stoveFlicker  = 0.94f + 0.06f * std::sin(t * 9.5f + 1.2f);

    std::vector<PointLight> lights;
    // 1-3. Three Hanging Brass Pendant Lamps over the kitchen island
    for (float lx : {-0.38f, 0.25f, 0.88f}) {
        lights.push_back({{lx, 2.08f, 0.85f}, {1.00f, 0.78f, 0.46f}, 2.25f * lampScale, 4.8f});
    }
    // 4-5. Under-Cabinet Warm LED Lights (left back counter)
    lights.push_back({{-1.82f, 1.60f, -2.42f}, {1.00f, 0.84f, 0.60f}, 1.35f * lampScale, 3.2f});
    lights.push_back({{-1.02f, 1.60f, -2.42f}, {1.00f, 0.84f, 0.60f}, 1.35f * lampScale, 3.2f});
    // 6-7. Floating Shelf Warm Under-Lights (right back counter)
    lights.push_back({{ 1.26f, 1.56f, -2.46f}, {1.00f, 0.82f, 0.56f}, 1.25f * lampScale, 3.1f});
    lights.push_back({{ 1.90f, 1.56f, -2.46f}, {1.00f, 0.82f, 0.56f}, 1.25f * lampScale, 3.1f});
    // 8. Range Hood Task Light over Stove & Copper Pot
    lights.push_back({{ 0.25f, 1.72f, -2.35f}, {1.00f, 0.86f, 0.66f}, 1.65f * lampScale, 3.4f});
    // 9-10. Glowing Stove Burners (flickering warm orange fire)
    lights.push_back({{ 0.05f, 1.02f, -2.18f}, {1.00f, 0.44f, 0.12f}, 0.95f * stoveFlicker, 1.8f});
    lights.push_back({{ 0.45f, 1.01f, -2.50f}, {1.00f, 0.44f, 0.12f}, 0.70f * stoveFlicker, 1.6f});
    // 11. Warm Glowing Oven Interior Light
    lights.push_back({{ 0.25f, 0.42f, -1.82f}, {1.00f, 0.54f, 0.20f}, 1.15f * lampScale, 2.3f});
    // 12. Cozy Pillar Candle on Island
    lights.push_back({{ 0.35f, 1.12f,  1.02f}, {1.00f, 0.66f, 0.26f}, 1.10f * candleFlicker * std::max(lampScale, 0.7f), 2.5f});
    // 13-14. Window Sky-Bounce Fill Lights (matches time of day!)
    glm::vec3 winCol = (timePreset == 0) ? glm::vec3(1.00f, 0.64f, 0.34f)
                     : (timePreset == 1) ? glm::vec3(0.86f, 0.94f, 1.00f)
                                         : glm::vec3(0.32f, 0.44f, 0.78f);
    float winInt = (timePreset == 0) ? 1.85f : (timePreset == 1 ? 2.20f : 0.65f);
    lights.push_back({{-2.55f, 1.78f, -0.45f}, winCol, winInt, 5.2f});
    lights.push_back({{-2.55f, 1.78f,  0.48f}, winCol, winInt, 5.2f});

    return lights;
}

Views CozyKitchenScene::cameraPresets() const {
    Views views = {{
    {"1. Cozy Overview",   { 0.05f, 1.05f, -0.35f}, 6.1f,  39.0f, 23.0f},
    {"2. Island & Candle", { 0.25f, 0.98f,  0.75f}, 2.4f,  52.0f, 18.0f},
    {"3. Stove & Steam",   { 0.20f, 1.20f, -2.15f}, 2.5f,  68.0f, 14.0f},
    {"4. Window & Sink",   {-2.10f, 1.25f,  0.15f}, 3.0f,  15.0f, 16.0f},
    {"5. Animated Fox",    { 0.00f, 0.35f,  0.60f}, 2.1f,  18.0f, 22.0f},
    }};
    views[4].target = foxPos + glm::vec3(0, 0.28f, 0);
    return views;
}

void CozyKitchenScene::drawForward(const glm::mat4& view, const glm::mat4& proj,
        const glm::vec3& eye, const EnvironmentLighting& env, const RenderSettings& cfg, const ForwardLight&) const {
    if (cfg.enableSunbeams)
        atmoFx.draw(view, proj, eye, glm::normalize(env.sunDir), env.sunColor, cfg.timePreset);
    if (cfg.enableSteam) steamSys.draw(view, proj, env.steamTint);
}

void CozyKitchenScene::onGui(RenderSettings& cfg) {
    ImGui::Checkbox("Window Sunbeams & Dust", &cfg.enableSunbeams);
    ImGui::Checkbox("Simmering Pot Steam", &cfg.enableSteam);
    if (ImGui::CollapsingHeader("Skeletal Animation (Fox.glb)")) {
        ImGui::Checkbox("Auto Patrol Kitchen", &foxAutoPatrol);
        ImGui::Checkbox("Pause Animation", &animator.paused);
        ImGui::SliderFloat("Anim Speed", &animator.speed, 0.2f, 2.5f);
        if (!foxAutoPatrol && animator.clipCount() > 0) {
            const char* clipLabels[] = {"Survey", "Walk", "Run"};
            ImGui::Combo("Clip", &foxManualClip, clipLabels, std::min(animator.clipCount(), 3));
        }
    }
}
