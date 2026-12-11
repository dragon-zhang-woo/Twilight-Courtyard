#include "CourtyardScene.h"

#include <imgui.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace {

// Smooth 1D value noise in [0, 1] for organic candle/lantern flicker.
float hash11(int n) {
    unsigned int x = (unsigned int)n * 374761393u + 668265263u;
    x = (x ^ (x >> 13)) * 1274126177u;
    return (float)((x ^ (x >> 16)) & 0x00FFFFFFu) / 16777216.0f;
}

float valueNoise1D(float x) {
    int i = (int)std::floor(x);
    float f = x - (float)i;
    float u = f * f * (3.0f - 2.0f * f);
    return glm::mix(hash11(i), hash11(i + 1), u);
}

}  // namespace

bool CourtyardScene::init() {
    const std::string base = "resources/models/courtyard/";
    if (!layout.load(base + "courtyard_markers.glb")) return false;
    const auto cameras = layout.markersWithPrefix("CAM_");
    const auto lightMarkers = layout.markersWithPrefix("LIGHT_");
    if (cameras.size() != views.size() || lightMarkers.empty() || lightMarkers.size() > 24) {
        std::cerr << "Expected five cameras and 1-24 lights in the marker file\n";
        return false;
    }

    const char* names[] = {"1. Entrance", "2. Fountain", "3. Arcade", "4. Lamps", "5. Path"};
    const float distances[] = {15.5f, 5.9f, 11.0f, 10.0f, 6.0f};
    for (size_t i = 0; i < views.size(); ++i) {
        const auto& pose = cameras[i].second;
        const auto back = glm::normalize(glm::vec3(pose[2]));
        views[i] = {names[i], glm::vec3(pose[3]) - distances[i] * back, distances[i],
                    glm::degrees(std::atan2(back.z, back.x)),
                    glm::degrees(std::asin(glm::clamp(back.y, -1.0f, 1.0f)))};
    }

    lamps.clear();
    for (size_t i = 0; i < lightMarkers.size(); ++i) {
        const auto& m = lightMarkers[i];
        const bool isFountain = (m.first.find("fountain") != std::string::npos);
        LampRig rig;
        rig.name = m.first;
        rig.basePos = glm::vec3(m.second[3]);
        rig.seed = (float)i * 7.31f + 1.17f;
        if (isFountain) {
            rig.color = {1.0f, 0.56f, 0.24f};
            rig.baseIntensity = 4.5f;
            rig.radius = 5.2f;
            rig.hasLanternModel = false;
        } else {
            rig.color = {1.0f, 0.50f, 0.18f};
            rig.baseIntensity = 6.2f;
            rig.radius = 5.4f;
            rig.hasLanternModel = true;
            rig.lanternTransform = m.second;
        }
        lamps.push_back(std::move(rig));
    }

    planterTransforms.clear();
    for (const auto& m : layout.markersWithPrefix("PROP_pot_")) {
        planterTransforms.push_back(m.second);
    }

    fernTransforms.clear();
    for (const auto& m : layout.markersWithPrefix("PROP_fern_pot_")) {
        fernTransforms.push_back(m.second * glm::scale(glm::mat4(1.0f), glm::vec3(0.52f)));
    }
    for (const auto& m : layout.markersWithPrefix("PROP_fern_gnd_")) {
        fernTransforms.push_back(m.second * glm::scale(glm::mat4(1.0f), glm::vec3(0.86f)));
    }

    if (!architecture.load(base + "courtyard_static.glb") || architecture.meshes.empty()) return false;
    if (!lanternModel.load(base + "lantern.glb")) return false;
    if (!planterModel.load(base + "planter_pot.glb")) return false;
    if (!fernModel.load(base + "fern.glb")) return false;

    // T13: Courtyard Fox skeletal patrol along Catmull-Rom PATH_fox_* markers
    std::vector<glm::vec3> pathPts;
    for (const auto& m : layout.markersWithPrefix("PATH_fox_")) {
        glm::vec3 p = glm::vec3(m.second[3]);
        p.y = 0.0f;
        pathPts.push_back(p);
    }
    foxPath.build(pathPts, 256);
    foxStopDists.clear();
    for (const auto& m : layout.markersWithPrefix("STOP_fox_")) {
        glm::vec3 p = glm::vec3(m.second[3]);
        p.y = 0.0f;
        foxStopDists.push_back(foxPath.nearestDistance(p));
    }
    if (foxModel.load(base + "fox_hq.glb") || foxModel.load("resources/models/khronos/Fox.glb")) {
        foxAnimator.bind(&foxModel);
        if (foxAnimator.clipCount() > 1) foxAnimator.playClip(1, true);
        foxBaseNorm = foxModel.normalizedGroundMatrix(0.55f);
        if (foxPath.valid()) {
            // Start clearly visible on the sunny south-east side of the fountain ring (view 1, 2, 5!)
            foxDist = foxPath.length() * 0.14f;
            glm::vec3 tangent(0, 0, 1);
            foxPath.samplePose(foxDist, foxPos, tangent);
            foxYaw = glm::degrees(std::atan2(tangent.x, tangent.z));
        }
    }

    // T14: Instanced HDR embers anchored strictly to EMBER_sconce_* markers
    std::vector<glm::vec3> emberOrigins;
    for (const auto& m : layout.markersWithPrefix("EMBER_")) {
        emberOrigins.push_back(glm::vec3(m.second[3]));
    }
    if (!emberSys.init(emberOrigins, 18)) return false;

    setTimePreset(0, true);

    auto countTris = [](const Model& m) {
        size_t t = 0;
        for (const auto& mesh : m.meshes) t += (size_t)mesh.indexCount / 3;
        return t;
    };
    size_t lanternCount = 0;
    for (const auto& l : lamps) if (l.hasLanternModel) ++lanternCount;
    const size_t totalDrawCalls = architecture.meshes.size()
        + lanternCount * lanternModel.meshes.size()
        + planterTransforms.size() * planterModel.meshes.size()
        + fernTransforms.size() * fernModel.meshes.size()
        + (foxModel.hasSkeleton ? foxModel.meshes.size() : 0)
        + 1;  // instanced EmberSystem
    const size_t totalTris = countTris(architecture)
        + lanternCount * countTris(lanternModel)
        + planterTransforms.size() * countTris(planterModel)
        + fernTransforms.size() * countTris(fernModel)
        + (foxModel.hasSkeleton ? countTris(foxModel) : 0);

    std::cout << "[Markers] " << cameras.size() << " views, " << lamps.size() << " lights ("
              << lanternCount << " lanterns), " << planterTransforms.size() << " planters, "
              << fernTransforms.size() << " ferns, " << pathPts.size() << " path nodes, "
              << foxStopDists.size() << " stops, " << emberOrigins.size() << " emitters\n";
    std::cout << "[Stats] Courtyard scene: " << totalDrawCalls << " draw calls, "
              << totalTris << " rendered tris\n";
    return true;
}

EnvironmentLighting CourtyardScene::baseEnvironment(int preset) const {
    EnvironmentLighting e;
    e.skyReflectBlend = 0.88f;
    e.skyboxPresetA = std::clamp(preset, 0, 2);
    e.skyboxPresetB = e.skyboxPresetA;
    e.skyboxBlend = 0.0f;
    if (preset == 0) {
        // Golden Twilight Sunset: warm low southwest sun vs cool twilight blue sky fill
        e.sunDir = glm::normalize(glm::vec3(-0.69165f, 0.215f, -0.689f));
        e.sunColor = {1.0f, 0.58f, 0.28f};
        e.sunIntensity = 5.0f;
        e.skyAmbient = {0.40f, 0.49f, 0.72f};
        e.groundAmbient = {0.26f, 0.20f, 0.16f};
        e.ambientIntensity = 0.56f;
        e.emissiveScale = 0.95f;
    } else if (preset == 1) {
        // Clear Morning: crisp high sun, lanterns off
        e.sunDir = glm::normalize(glm::vec3(0.52f, 0.68f, -0.50f));
        e.sunColor = {1.0f, 0.94f, 0.83f};
        e.sunIntensity = 3.8f;
        e.skyAmbient = {0.54f, 0.66f, 0.84f};
        e.groundAmbient = {0.28f, 0.25f, 0.22f};
        e.ambientIntensity = 0.62f;
        e.emissiveScale = 0.04f;
    } else {
        // Starlit Courtyard Night: cool moonlight + rich warm lantern pools
        e.sunDir = glm::normalize(glm::vec3(-0.22f, 0.78f, 0.53f));
        e.sunColor = {0.42f, 0.58f, 1.0f};
        e.sunIntensity = 0.72f;
        e.skyAmbient = {0.07f, 0.12f, 0.25f};
        e.groundAmbient = {0.035f, 0.045f, 0.08f};
        e.ambientIntensity = 0.34f;
        e.emissiveScale = 1.45f;
    }
    return e;
}

float CourtyardScene::presetLightScale(int preset) const {
    if (preset == 1) return 0.0f;   // Morning: lanterns extinguished
    if (preset == 0) return 0.65f;  // Sunset: warm accent lanterns
    return 1.35f;                   // Night: vivid lantern & fountain pools
}

float CourtyardScene::currentLightScale() const {
    float t = std::clamp(presetBlend, 0.0f, 1.0f);
    t = t * t * (3.0f - 2.0f * t);
    return glm::mix(fromLightScale, presetLightScale(targetPreset), t);
}

float CourtyardScene::evalFlicker(float t, float seed) const {
    if (!enableFlicker || flickerStrength <= 1e-4f) return 1.0f;
    float n1 = valueNoise1D(t * 6.0f + seed);
    float n2 = valueNoise1D(t * 19.0f + seed * 1.73f);
    float raw = 0.82f + 0.13f * (n1 * 2.0f - 0.5f) + 0.05f * (n2 * 2.0f - 0.5f);
    return glm::mix(1.0f, std::clamp(raw, 0.68f, 1.16f), flickerStrength);
}

void CourtyardScene::setTimePreset(int preset, bool instant) {
    int clamped = std::clamp(preset, 0, 2);
    if (instant) {
        prevPreset = targetPreset = clamped;
        presetBlend = 1.0f;
        fromEnvSnapshot = baseEnvironment(clamped);
        fromLightScale = presetLightScale(clamped);
        return;
    }
    if (clamped == targetPreset) return;
    // Capture current blended lighting as start state so mid-transition switches stay seamless
    fromEnvSnapshot = environment(targetPreset);
    fromEnvSnapshot.skyboxPresetA = (presetBlend < 0.5f) ? prevPreset : targetPreset;
    fromLightScale = currentLightScale();
    prevPreset = fromEnvSnapshot.skyboxPresetA;
    targetPreset = clamped;
    presetBlend = 0.0f;
}

void CourtyardScene::update(float dt, float elapsedTime) {
    simElapsed = elapsedTime;

    // 1. Advance smooth day-night transition (1.5s default)
    if (presetBlend < 1.0f) {
        float dur = std::max(transitionDuration, 0.05f);
        presetBlend = std::min(1.0f, presetBlend + dt / dur);
    }

    // 2. Update synchronized per-lamp flame flicker factors
    for (auto& lamp : lamps) {
        lamp.currentFlicker = evalFlicker(elapsedTime, lamp.seed);
    }

    // 3. Update skeletal Fox patrol along Catmull-Rom ring + crossfade at STOP_fox_* markers
    if (foxModel.hasSkeleton) {
        if (foxAutoPatrol && !foxAnimator.paused && foxPath.valid()) {
            if (foxPauseTimer > 0.0f) {
                foxPauseTimer -= dt;
                if (foxAnimator.clipCount() > 0 && foxAnimator.currentClip() != 0) {
                    foxAnimator.crossfadeTo(0, foxCrossfadeSec);  // Survey
                }
            } else {
                if (foxAnimator.clipCount() > 1 && foxAnimator.currentClip() != 1) {
                    foxAnimator.crossfadeTo(1, foxCrossfadeSec);  // Walk
                }
                const float len = foxPath.length();
                const float prevD = foxDist;
                const float step = foxWalkSpeed * dt * foxAnimator.speed;
                foxDist = std::fmod(foxDist + step, len);
                if (foxDist < 0.0f) foxDist += len;

                // Check if we crossed any STOP_fox_* marker during this frame
                for (int si = 0; si < (int)foxStopDists.size(); ++si) {
                    float sd = foxStopDists[si];
                    bool crossed = (prevD <= foxDist)
                        ? (prevD < sd && sd <= foxDist)
                        : (prevD < sd || sd <= foxDist);
                    if (crossed && si != lastStopIdx) {
                        foxDist = sd;
                        foxPauseTimer = 2.5f;
                        lastStopIdx = si;
                        foxAnimator.crossfadeTo(0, foxCrossfadeSec);
                        break;
                    }
                }
                if (foxPauseTimer <= 0.0f && lastStopIdx >= 0) {
                    float dToLast = std::abs(foxDist - foxStopDists[lastStopIdx]);
                    dToLast = std::min(dToLast, len - dToLast);
                    if (dToLast > 0.6f) lastStopIdx = -1;
                }

                glm::vec3 tangent(0.0f, 0.0f, 1.0f);
                foxPath.samplePose(foxDist, foxPos, tangent);
                foxPos.y = 0.0f;  // Ground paws strictly to cobblestone surface
                float desiredYaw = glm::degrees(std::atan2(tangent.x, tangent.z));
                float diff = desiredYaw - foxYaw;
                while (diff > 180.0f) diff -= 360.0f;
                while (diff < -180.0f) diff += 360.0f;
                foxYaw += diff * std::min(1.0f, dt * 6.0f);
            }
        } else if (!foxAutoPatrol) {
            if (foxAnimator.currentClip() != foxManualClip) {
                foxAnimator.crossfadeTo(foxManualClip, foxCrossfadeSec);
            }
        }
        foxAnimator.update(dt);
    }

    // 4. Update rising lantern ember particles
    emberSys.update(dt, elapsedTime);
}

void CourtyardScene::drawOpaque(const Shader& shader, bool materials) const {
    shader.setInt("uUseSkinning", 0);
    architecture.draw(shader, glm::mat4(1.0f), materials);

    const float baseEmissive = environment(targetPreset).emissiveScale;
    for (const auto& lamp : lamps) {
        if (!lamp.hasLanternModel) continue;
        if (materials) {
            shader.setFloat("uEmissiveScale", baseEmissive * lamp.currentFlicker);
        }
        lanternModel.draw(shader, lamp.lanternTransform, materials);
    }
    if (materials) {
        shader.setFloat("uEmissiveScale", baseEmissive);
    }

    for (const auto& xform : planterTransforms) planterModel.draw(shader, xform, materials);
    for (const auto& xform : fernTransforms)    fernModel.draw(shader, xform, materials);

    // Skeletal Fox (casts shadow in Pass 1 and renders PBR in Pass 2)
    if (foxModel.hasSkeleton) {
        shader.setInt("uUseSkinning", 1);
        shader.setMat4Array("uBoneMatrices", foxAnimator.boneMatrices().data(), MAX_BONES);
        glm::mat4 foxWorld = glm::translate(glm::mat4(1.0f), foxPos) *
                             glm::rotate(glm::mat4(1.0f), glm::radians(foxYaw), glm::vec3(0, 1, 0)) *
                             foxBaseNorm;
        foxModel.draw(shader, foxWorld, materials);
        shader.setInt("uUseSkinning", 0);
    }
}

void CourtyardScene::drawForward(const glm::mat4& view, const glm::mat4& proj, const glm::vec3&,
                                 const EnvironmentLighting&, const RenderSettings& cfg) const {
    // Embers glow softly at sunset and vividly at night; automatically off in morning
    emberSys.draw(view, proj, currentLightScale(), cfg.bloomThreshold);
}

Views CourtyardScene::cameraPresets() const {
    return views;
}

EnvironmentLighting CourtyardScene::environment(int preset) const {
    // If caller asks for a different preset without calling setTimePreset, evaluate it cleanly
    if (preset != targetPreset && presetBlend >= 1.0f) {
        return baseEnvironment(preset);
    }
    EnvironmentLighting targetEnv = baseEnvironment(targetPreset);
    if (presetBlend >= 0.999f) {
        return targetEnv;
    }
    return lerpEnvironment(fromEnvSnapshot, targetEnv, presetBlend);
}

std::vector<PointLight> CourtyardScene::pointLights(int preset, float elapsedTime) const {
    const float scale = (preset != targetPreset && presetBlend >= 1.0f)
        ? presetLightScale(preset)
        : currentLightScale();
    std::vector<PointLight> result;
    result.reserve(lamps.size());
    for (const auto& lamp : lamps) {
        float flk = evalFlicker(elapsedTime, lamp.seed);
        glm::vec3 jitter(0.0f);
        if (enableFlicker && flickerStrength > 1e-4f) {
            float j = 0.018f * flickerStrength;
            jitter = glm::vec3((valueNoise1D(elapsedTime * 9.0f + lamp.seed) - 0.5f) * j,
                               (valueNoise1D(elapsedTime * 11.0f + lamp.seed * 1.9f) - 0.5f) * j,
                               (valueNoise1D(elapsedTime * 8.5f + lamp.seed * 2.7f) - 0.5f) * j);
        }
        result.push_back({lamp.basePos + jitter, lamp.color, lamp.baseIntensity * scale * flk, lamp.radius});
    }
    return result;
}

void CourtyardScene::onGui(RenderSettings&) {
    if (ImGui::CollapsingHeader("Courtyard Atmosphere & Fox", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderFloat("Day/Night Blend (s)", &transitionDuration, 0.2f, 4.0f);
        ImGui::Checkbox("Lantern Flicker", &enableFlicker);
        if (enableFlicker) ImGui::SliderFloat("Flicker Amount", &flickerStrength, 0.0f, 1.5f);
        ImGui::Checkbox("Lantern Embers", &emberSys.enabled);
        if (emberSys.enabled) ImGui::SliderFloat("Ember Intensity", &emberSys.intensity, 0.2f, 2.0f);

        ImGui::Separator();
        ImGui::Checkbox("Fox Auto-Patrol (Spline)", &foxAutoPatrol);
        ImGui::Checkbox("Pause Fox", &foxAnimator.paused);
        ImGui::SliderFloat("Fox Walk Speed", &foxWalkSpeed, 0.25f, 1.8f);
        ImGui::SliderFloat("Anim Crossfade (s)", &foxCrossfadeSec, 0.05f, 0.8f);
        if (!foxAutoPatrol && foxAnimator.clipCount() > 0) {
            const char* clips[] = {"Survey", "Walk", "Run"};
            int maxC = std::min(foxAnimator.clipCount(), 3);
            ImGui::Combo("Fox Clip", &foxManualClip, clips, maxC);
        } else {
            ImGui::TextDisabled("Fox State: %s", foxPauseTimer > 0.0f ? "Surveying at Stop" : "Walking Ring");
        }
    }

    if (!lamps.empty() && ImGui::CollapsingHeader("Courtyard Light Rig (16)")) {
        selectedLamp = std::clamp(selectedLamp, 0, (int)lamps.size() - 1);
        if (ImGui::BeginCombo("Lamp", lamps[selectedLamp].name.c_str())) {
            for (int i = 0; i < (int)lamps.size(); ++i) {
                if (ImGui::Selectable(lamps[i].name.c_str(), i == selectedLamp)) selectedLamp = i;
            }
            ImGui::EndCombo();
        }
        auto& l = lamps[selectedLamp];
        ImGui::ColorEdit3("Color", &l.color.x);
        ImGui::SliderFloat("Base Intensity", &l.baseIntensity, 0.0f, 16.0f);
        ImGui::SliderFloat("Radius (m)", &l.radius, 1.5f, 12.0f);
        if (ImGui::Button("Print & Copy Lamp Params")) {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2);
            for (const auto& item : lamps) {
                oss << item.name << " pos=(" << item.basePos.x << "," << item.basePos.y << "," << item.basePos.z
                    << ") col=(" << item.color.r << "," << item.color.g << "," << item.color.b
                    << ") I=" << item.baseIntensity << " R=" << item.radius << "\n";
            }
            std::string dump = oss.str();
            std::cout << "[LightRig Dump]\n" << dump;
            ImGui::SetClipboardText(dump.c_str());
        }
    }
}
