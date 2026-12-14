#include "resource/Texture.h"
#include "scene/FoxPatrol.h"
#include <GLFW/glfw3.h>
#include <iostream>
#include <stdexcept>

static void require(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}

static void checkClips(const char* file, int bones, const std::vector<std::string>& names) {
    Model model;
    require(model.load(file), "cannot load fox");
    Animator a;
    a.bind(&model);
    require(a.boneCount() == bones && a.clipCount() == int(names.size()), "rig mismatch");
    for (int i = 0; i < a.clipCount(); ++i) {
        a.playClip(i, true);
        const float duration = a.durationSeconds();
        require(duration > 0 && a.clipName(i) == names[i], "clip mismatch");
        a.paused = false;
        for (float speed : {.1f, 1.f, 3.f}) {
            a.speed = speed;
            a.seekSeconds(0);
            a.update(.1f);
            require(std::abs(a.timeSeconds() - .1f * speed) < .0001f, "speed");
        }
        a.paused = true;
        a.seekSeconds(duration);
        require(std::abs(a.timeSeconds() - duration) < .0001f, "seek end");
        a.seekSeconds(0);
        const auto start = a.boneMatrices();
        a.seekSeconds(1.f / 30);
        require(a.boneMatrices() != start, "step pose");
        a.paused = false;
        a.crossfadeTo((i + 1) % a.clipCount(), 2.f);
        a.update(1.f);
        require(std::abs(a.blendWeight() - .5f) < .0001f, "fade midpoint");
        a.paused = true;
        const auto pose = a.boneMatrices();
        a.update(3.f);
        require(a.boneMatrices() == pose && a.blendWeight() == .5f, "pause while blending");
        a.paused = false;
        a.update(1.f);
        require(a.sourceClip() == -1 && a.blendWeight() == 1.f, "finish fade");
        a.crossfadeTo(i, 0.f);
        require(a.currentClip() == i && a.sourceClip() == -1, "instant change");
        std::cout << "[Clip] " << a.clipName(i) << " " << duration << " s OK\n";
    }
}

static void checkRoute() {
    Model markers;
    require(markers.load("resources/models/courtyard/courtyard_markers.glb"), "missing layout");
    auto path = markers.markersWithPrefix("PATH_fox_");
    auto stops = markers.markersWithPrefix("STOP_fox_");
    auto pots = markers.markersWithPrefix("PROP_pot_");
    FoxPatrol patrol;
    require(path.size() == 12 && stops.size() == 3 && pots.size() == 10, "markers");
    require(!patrol.build({}, stops) && !patrol.build(path, {}), "invalid route");
    require(patrol.build(path, stops), "route");
    glm::vec3 p, dir;
    patrol.pose(p, dir);
    float hero = 100, eye = 100, basin = 100, pot = 100;
    int events = 0, ticks = 0;
    // Ten minutes of fixed simulation time, independent of the GPU soak.
    for (int i = 0; i < 36000; ++i) {
        bool waiting = patrol.stopped();
        auto last = p;
        patrol.advance(1.f / 60, 1.f);
        patrol.pose(p, dir);
        require(glm::length(p - last) <= .0131f && glm::dot(dir,dir) > .99f, "discontinuity");
        if (!waiting && patrol.stopped()) {
            const auto& target = stops[(events + 1) % 3];
            require(glm::distance(p, glm::vec3(target.second[3])) < .002f, "stop order");
            ++events;
            ticks = 0;
        }
        if (waiting) {
            ++ticks;
            require(p == last, "drift during wait");
            if (!patrol.stopped()) require(ticks == 150, "wait duration");
        }
        hero = std::min(hero, glm::distance(p, {-1.58f, 0.f, .28f}));
        eye = std::min(eye, glm::distance(p, {-2.72f, 0.f, -.58f}));
        basin = std::min(basin, glm::distance(p, {0.f, 0.f, 2.f}));
        for (auto& m : pots) pot = std::min(pot, glm::distance(p, glm::vec3(m.second[3])));
    }
    std::cout << "[Route] stops=" << events << " hero=" << hero << " camera=" << eye
              << " fountain=" << basin << " pots=" << pot << '\n';
    require(events >= 48 && hero > 1 && eye > .8f && basin > 2.6f && pot > 1, "route clearance");
}

int main() try {
    require(glfwInit() != 0, "GLFW");
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    GLFWwindow* window = glfwCreateWindow(64, 64, "Animation checks", nullptr, nullptr);
    require(window != nullptr, "OpenGL");
    glfwMakeContextCurrent(window);
    require(gladLoadGLLoader((GLADloadproc)glfwGetProcAddress) != 0, "GLAD");
    checkClips("resources/models/courtyard/fox_groom.glb", 18, {"Groom", "IdleAlert"});
    checkClips("resources/models/khronos/Fox.glb", 24, {"Survey", "Walk", "Run"});
    checkRoute();
    require(glGetError() == GL_NO_ERROR, "OpenGL error");
    TextureLoader::releaseAll();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAILED: " << e.what() << '\n';
    return 1;
}
