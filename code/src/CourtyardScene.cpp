#include "CourtyardScene.h"

bool CourtyardScene::init() {
    return architecture.load("resources/models/courtyard/blockout.obj") &&
           maskTest.load("resources/models/courtyard/mask.gltf");
}

void CourtyardScene::drawOpaque(const Shader& shader, bool materials) const {
    shader.setInt("uUseSkinning", 0);
    architecture.draw(shader, glm::mat4(1.0f), materials);
    maskTest.draw(shader, glm::mat4(1.0f), materials);
}

Views CourtyardScene::cameraPresets() const {
    return {{
        {"1. Entrance", {0, 1.7f, 2}, 13, -90, 0},
        {"2. Fountain", {0, 1, 2}, 5, -50, 12},
        {"3. Arcade", {7, 2, 1}, 10, -90, 0},
        {"4. Lamps", {5, 2, 3}, 8, -140, 5},
        {"5. Mask test", {2, 0.55f, -1}, 4, -90, 20}
    }};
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

std::vector<PointLight> CourtyardScene::pointLights(int, float) const {
    return {};
}
