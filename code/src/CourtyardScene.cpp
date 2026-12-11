#include "CourtyardScene.h"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <iostream>

bool CourtyardScene::init() {
    const std::string base = "resources/models/courtyard/";
    if (!layout.load(base + "courtyard_markers.glb")) return false;
    const auto cameras = layout.markersWithPrefix("CAM_");
    const auto lamps = layout.markersWithPrefix("LIGHT_");
    if (cameras.size() != views.size() || lamps.empty() || lamps.size() > 24) {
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

    lights.clear();
    lanternTransforms.clear();
    for (const auto& m : lamps) {
        lights.push_back({glm::vec3(m.second[3]), {1.0f, 0.50f, 0.18f}, 7.2f, 5.6f});
        lanternTransforms.push_back(m.second);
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

    auto countTris = [](const Model& m) {
        size_t t = 0;
        for (const auto& mesh : m.meshes) t += (size_t)mesh.indexCount / 3;
        return t;
    };
    const size_t totalDrawCalls = architecture.meshes.size()
        + lanternTransforms.size() * lanternModel.meshes.size()
        + planterTransforms.size() * planterModel.meshes.size()
        + fernTransforms.size() * fernModel.meshes.size();
    const size_t totalTris = countTris(architecture)
        + lanternTransforms.size() * countTris(lanternModel)
        + planterTransforms.size() * countTris(planterModel)
        + fernTransforms.size() * countTris(fernModel);

    std::cout << "[Markers] " << cameras.size() << " views, " << lights.size() << " lamps, "
              << planterTransforms.size() << " planters, " << fernTransforms.size() << " ferns, "
              << layout.markersWithPrefix("PATH_").size() << " path nodes, "
              << layout.markersWithPrefix("STOP_").size() << " stops, "
              << layout.markersWithPrefix("EMBER_").size() << " emitters\n";
    std::cout << "[Stats] Courtyard scene: " << totalDrawCalls << " draw calls, "
              << totalTris << " rendered tris\n";
    return true;
}

void CourtyardScene::drawOpaque(const Shader& shader, bool materials) const {
    shader.setInt("uUseSkinning", 0);
    architecture.draw(shader, glm::mat4(1.0f), materials);
    for (const auto& xform : lanternTransforms) lanternModel.draw(shader, xform, materials);
    for (const auto& xform : planterTransforms) planterModel.draw(shader, xform, materials);
    for (const auto& xform : fernTransforms)    fernModel.draw(shader, xform, materials);
}

Views CourtyardScene::cameraPresets() const {
    return views;
}

EnvironmentLighting CourtyardScene::environment(int preset) const {
    EnvironmentLighting e;
    e.skyReflectBlend = 0.88f;
    if (preset == 0) {
        // Golden Twilight Sunset: warm low southwest sun vs cool twilight blue sky fill
        e.sunDir = {-0.69165f, 0.215f, -0.689f};
        e.sunColor = {1.0f, 0.58f, 0.28f};
        e.sunIntensity = 5.0f;
        e.skyAmbient = {0.40f, 0.49f, 0.72f};
        e.groundAmbient = {0.26f, 0.20f, 0.16f};
        e.ambientIntensity = 0.56f;
        e.emissiveScale = 0.95f;
    } else if (preset == 1) {
        // Clear Morning: crisp high sun, lanterns off
        e.sunDir = {0.52f, 0.68f, -0.50f};
        e.sunColor = {1.0f, 0.94f, 0.83f};
        e.sunIntensity = 3.8f;
        e.skyAmbient = {0.54f, 0.66f, 0.84f};
        e.groundAmbient = {0.28f, 0.25f, 0.22f};
        e.ambientIntensity = 0.62f;
        e.emissiveScale = 0.04f;
    } else {
        // Starlit Courtyard Night: cool moonlight + rich warm lantern pools
        e.sunDir = {-0.22f, 0.78f, 0.53f};
        e.sunColor = {0.42f, 0.58f, 1.0f};
        e.sunIntensity = 0.75f;
        e.skyAmbient = {0.07f, 0.12f, 0.25f};
        e.groundAmbient = {0.035f, 0.045f, 0.08f};
        e.ambientIntensity = 0.34f;
        e.emissiveScale = 1.40f;
    }
    return e;
}

std::vector<PointLight> CourtyardScene::pointLights(int preset, float) const {
    auto result = lights;
    const float scale = (preset == 1) ? 0.0f : (preset == 0 ? 0.65f : 1.35f);
    for (auto& light : result) light.intensity *= scale;
    return result;
}
