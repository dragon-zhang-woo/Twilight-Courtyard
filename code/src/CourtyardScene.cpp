#include "CourtyardScene.h"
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
    const float distances[] = {15.9f, 5.9f, 11.f, 10.f, 6.f};
    for (size_t i = 0; i < views.size(); ++i) {
        const auto& pose = cameras[i].second;
        const auto back = glm::normalize(glm::vec3(pose[2]));
        views[i] = {names[i], glm::vec3(pose[3]) - distances[i]*back, distances[i],
                    glm::degrees(std::atan2(back.z, back.x)),
                    glm::degrees(std::asin(glm::clamp(back.y,-1.f,1.f)))};
    }
    lights.clear();
    for (const auto& m : lamps)
        lights.push_back({glm::vec3(m.second[3]), {1.f,0.48f,0.17f}, 8.f, 5.f});
    std::cout << "[Markers] " << cameras.size() << " views, " << lights.size() << " lamps, "
              << layout.markersWithPrefix("PATH_").size() << " path nodes, "
              << layout.markersWithPrefix("STOP_").size() << " stops, "
              << layout.markersWithPrefix("EMBER_").size() << " emitters\n";
    return architecture.load(base + "blockout.obj") && maskTest.load(base + "mask.gltf");
}

void CourtyardScene::drawOpaque(const Shader& shader, bool materials) const {
    shader.setInt("uUseSkinning", 0);
    architecture.draw(shader, glm::mat4(1.0f), materials);
    maskTest.draw(shader, glm::mat4(1.0f), materials);
}

Views CourtyardScene::cameraPresets() const {
    return views;
}

EnvironmentLighting CourtyardScene::environment(int preset) const {
    EnvironmentLighting e;
    if (preset == 0) {
        e.sunDir = {-0.69165f, 0.20791f, -0.69165f};
        e.sunColor = {1, 0.59f, 0.29f};
        e.sunIntensity = 4.7f;
        e.skyAmbient = {0.41f, 0.49f, 0.69f};
        e.groundAmbient = {0.29f, 0.22f, 0.19f};
    } else if (preset == 1) {
        e.sunDir = {0.52f, 0.68f, -0.5f};
        e.sunColor = {1, 0.93f, 0.81f};
        e.skyAmbient = {0.54f, 0.65f, 0.82f};
    } else {
        e.sunDir = {-0.22f, 0.78f, 0.53f};
        e.sunColor = {0.45f, 0.61f, 1};
        e.sunIntensity = 0.85f;
        e.skyAmbient = {0.07f, 0.12f, 0.26f};
        e.groundAmbient = {0.04f, 0.05f, 0.09f};
        e.ambientIntensity = 0.35f;
    }
    return e;
}

std::vector<PointLight> CourtyardScene::pointLights(int preset, float) const {
    auto result = lights;
    for (auto& light : result)
        light.intensity *= preset == 1 ? 0.f : (preset == 0 ? 0.6f : 1.3f);
    return result;
}
