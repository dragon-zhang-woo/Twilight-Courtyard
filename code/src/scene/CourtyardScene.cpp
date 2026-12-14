#include "scene/CourtyardScene.h"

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

    const char* names[] = {"1. Entrance", "2. Fountain", "3. Arcade", "4. Lamps", "5. Fox Close-up"};
    const float distances[] = {15.5f, 5.9f, 11.0f, 10.0f, 1.50f};
    for (size_t i = 0; i < views.size(); ++i) {
        const auto& pose = cameras[i].second;
        const auto back = glm::normalize(glm::vec3(pose[2]));
        views[i] = {names[i], glm::vec3(pose[3]) - distances[i] * back, distances[i],
                    glm::degrees(std::atan2(back.z, back.x)),
                    glm::degrees(std::asin(glm::clamp(back.y, -1.0f, 1.0f)))};
    }
    // Frame View 5 as an intimate 3/4 hero portrait of the seated grooming fox with fountain backdrop
    {
        const glm::vec3 foxTarget(-1.54f, 0.33f, 0.32f);
        const glm::vec3 camPos(-2.72f, 0.56f, -0.58f);
        const glm::vec3 diff = camPos - foxTarget;
        const float dist = glm::length(diff);
        const glm::vec3 back = diff / dist;
        views[4] = {"5. Fox Close-up", foxTarget, dist,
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

    // Seated sculpted Red Fox performing smooth in-place grooming near the fountain
    if (foxModel.load(base + "fox_groom.glb") || foxModel.load("resources/models/khronos/Fox.glb")) {
        hero.fade = 0.45f;
        hero.animator.bind(&foxModel);
        if (hero.animator.clipCount() > 0) {
            hero.animator.playClip(0, true);  // Clip 0 = Groom (10s paw-lick + flank-comb cycle)
            hero.animator.update(foxCycleTimer);  // Start right in an active paw-grooming pose
        }
        foxBaseNorm = foxModel.normalizedGroundMatrix(0.62f);
    }

    // The companion is optional. Keep the original courtyard usable if loading fails.
    patrolReady = route.build(layout.markersWithPrefix("PATH_fox_"), layout.markersWithPrefix("STOP_fox_"))
        && patrolModel.load("resources/models/khronos/Fox.glb")
        && patrolModel.hasSkeleton && patrolModel.clips.size() >= 2;
    if (patrolReady) {
        walker.animator.bind(&patrolModel);
        walker.animator.playClip(1, true);
        walker.animator.update(0.f);
        patrolBase = patrolModel.normalizedGroundMatrix(.49f);
    } else {
        std::cerr << "[Patrol] Companion or path unavailable, continuing without patrol.\n";
    }

    // T14: Instanced HDR embers anchored strictly to EMBER_sconce_* markers
    std::vector<glm::vec3> emberOrigins;
    for (const auto& m : layout.markersWithPrefix("EMBER_")) {
        emberOrigins.push_back(glm::vec3(m.second[3]));
    }
    if (!weatherProgram.load("shaders/weather.vert","shaders/weather.frag")) return false;
    weather = std::make_unique<module5::CourtyardWeather>(weatherProgram.id);
    weather->center = {0, 2.5f, 0};
    weather->halfSize = {8.75f, 2.45f, 11.f};
    if (!emberSys.init(emberOrigins, 18) || !water.init() || !stainedGlass.init()) return false;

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
        + (patrolReady ? patrolModel.meshes.size() : 0)
        + 3;  // instanced EmberSystem, water, and stained-glass dome
    const size_t totalTris = countTris(architecture)
        + lanternCount * countTris(lanternModel)
        + planterTransforms.size() * countTris(planterModel)
        + fernTransforms.size() * countTris(fernModel)
        + (foxModel.hasSkeleton ? countTris(foxModel) : 0)
        + (patrolReady ? countTris(patrolModel) : 0) + 3074;

    std::cout << "[Markers] " << cameras.size() << " views, " << lamps.size() << " lights ("
              << lanternCount << " lanterns), " << planterTransforms.size() << " planters, "
              << fernTransforms.size() << " ferns, " << emberOrigins.size() << " emitters, "
              << "1 seated grooming fox (" << hero.animator.clipCount() << " clips), "
              << (patrolReady ? 1 : 0) << " patrol fox (" << walker.animator.clipCount() << " clips)\n";
    std::cout << "[Stats] Courtyard scene: " << totalDrawCalls << " draw calls, "
              << totalTris << " rendered tris\n";
    return true;
}

EnvironmentLighting CourtyardScene::baseEnvironment(int preset) const {
    EnvironmentLighting e;
    e.scattering = preset == 0 ? 0.020f : (preset == 1 ? 0.007f : 0.f);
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

    // 3. Update seated Red Fox smooth in-place grooming <-> alert idle crossfade
    if (foxModel.hasSkeleton) {
        if (hero.driving() && hero.animator.clipCount() >= 2) {
            foxCycleTimer += dt * hero.animator.speed;
            const float groomDur = 10.0f;
            const float idleDur  = 5.0f;
            const float period   = groomDur + idleDur;
            if (foxCycleTimer >= period) foxCycleTimer = std::fmod(foxCycleTimer, period);
            const int desiredClip = (foxCycleTimer < groomDur) ? 0 : 1;
            if (hero.animator.currentClip() != desiredClip) {
                hero.animator.crossfadeTo(desiredClip, hero.fade);
            }
        }
        hero.animator.update(dt);
    }

    if (patrolReady && showWalker) {
        if (walker.driving()) {
            route.advance(dt, walker.animator.speed);
            walker.animator.crossfadeTo(route.stopped() ? 0 : 1, walker.fade);
        }
        walker.animator.update(dt);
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
        shader.setMat4Array("uBoneMatrices", hero.animator.boneMatrices().data(), MAX_BONES);
        glm::mat4 foxWorld = glm::translate(glm::mat4(1.0f), foxPos) *
                             glm::rotate(glm::mat4(1.0f), glm::radians(foxYaw), glm::vec3(0, 1, 0)) *
                             foxBaseNorm;
        foxModel.draw(shader, foxWorld, materials);
    }
    if (patrolReady && showWalker) {
        glm::vec3 pos, dir;
        route.pose(pos, dir);
        const glm::mat4 world = glm::translate(glm::mat4(1.f), pos)
            * glm::rotate(glm::mat4(1.f), std::atan2(dir.x, dir.z), glm::vec3(0, 1, 0))
            * patrolBase;
        shader.setInt("uUseSkinning", 1);
        shader.setMat4Array("uBoneMatrices", walker.animator.boneMatrices().data(), MAX_BONES);
        patrolModel.draw(shader, world, materials);
    }
    shader.setInt("uUseSkinning", 0);
}

void CourtyardScene::drawForward(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& eye,
                                 const EnvironmentLighting& env, const RenderSettings& cfg, const ForwardLight& light) const {
    const glm::mat4 vp = proj * view;
    stainedGlass.draw(vp, eye, env, cfg, light, currentLightScale());
    water.draw(vp, eye, env, cfg, light, simElapsed, currentLightScale());
    weather->draw(view, proj, simElapsed, cfg.weather, cfg.bloomThreshold);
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

void CourtyardScene::onGui(RenderSettings& cfg) {
    ImGui::Checkbox("Stained-glass dome", &cfg.enableStainedGlass);
    if (cfg.enableStainedGlass) ImGui::SliderFloat("Glass vibrancy", &cfg.glassVibrancy, 0.4f, 2.0f);
    ImGui::Checkbox("Fountain water", &cfg.enableWater);
    if (cfg.enableWater) ImGui::SliderFloat("Ripple strength", &cfg.rippleStrength, 0.f, .30f);
    ImGui::Checkbox("Sun shafts", &cfg.enableShafts);
    if (cfg.enableShafts) ImGui::SliderFloat("Shaft strength", &cfg.shaftStrength, 0.f, 2.f);
    if (ImGui::CollapsingHeader("Courtyard Atmosphere", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderFloat("Day/Night Blend (s)", &transitionDuration, 0.2f, 4.0f);
        ImGui::Checkbox("Lantern Flicker", &enableFlicker);
        if (enableFlicker) ImGui::SliderFloat("Flicker Amount", &flickerStrength, 0.0f, 1.5f);
        ImGui::Checkbox("Lantern Embers", &emberSys.enabled);
        if (emberSys.enabled) ImGui::SliderFloat("Ember Intensity", &emberSys.intensity, 0.2f, 2.0f);
    }
    if (ImGui::CollapsingHeader("Animation | Grooming fox"))
        hero.draw("Auto groom");

    if (ImGui::CollapsingHeader("Animation | Patrol fox")) {
        if (patrolReady) {
            ImGui::Checkbox("Show patrol fox", &showWalker);
            if (showWalker) walker.draw("Auto patrol");
        } else ImGui::TextDisabled("Fox or patrol route unavailable");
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
