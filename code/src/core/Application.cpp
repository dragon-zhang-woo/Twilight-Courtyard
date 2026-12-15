#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <imgui.h>

#include "core/Camera.h"
#include "scene/CourtyardTour.h"
#include "scene/CourtyardScene.h"
#include "render/Skybox.h"
#include <memory>
#include "render/Renderer.h"
#include "scene/Scene.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
#include "core/Application.h"
#include "core/Window.h"
#include "ui/DebugUI.h"
#include "resource/Screenshot.h"

#include <stdexcept>
#include <numeric>

namespace {
float number(const std::string& text, float lo, float hi) {
    size_t end = 0;
    const float n = std::stof(text, &end);
    if (end != text.size() || !std::isfinite(n) || n < lo || n > hi)
        throw std::invalid_argument("Invalid value: " + text);
    return n;
}

void checkGL() {
    const auto err = glGetError();
    if (err != GL_NO_ERROR) throw std::runtime_error("GL error " + std::to_string(err));
}

void frameHash(int w, int h, const RenderSettings& cfg) {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char byte : Screenshot::readFramebufferRgb(w, h)) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    }
    std::cout << "[FrameHash] " << std::hex << hash << std::dec
              << " softShadows=" << cfg.softShadows << " dof=" << cfg.enableDoF
              << " temperature=" << cfg.gradeTemperature << " contrast=" << cfg.gradeContrast
              << " saturation=" << cfg.gradeSaturation << '\n';
}

void ablation(RenderSettings& cfg, GpuTimer& gpu, const std::function<void()>& render) {
    struct Variant { const char* name; bool RenderSettings::*flag; };
    const Variant cases[] = {{"all_on", nullptr}, {"hard_shadow", &RenderSettings::softShadows},
        {"no_bloom", &RenderSettings::enableBloom}, {"no_fxaa", &RenderSettings::enableFXAA},
        {"no_ssao", &RenderSettings::enableSSAO}, {"no_shafts", &RenderSettings::enableShafts},
        {"dof_on", &RenderSettings::enableDoF}};
    // Offline frames do not swap buffers. Reserve all timestamp slots so the
    // CPU can queue the entire batch without dropping pending GPU queries.
    constexpr int frames = 100;
    gpu.init(frames);
    const auto saved = cfg;
    std::cout << "[Ablation] variant,shadow_ms,gbuffer_ms,ssao_ms,lighting_ms,forward_ms,"
                 "bloom_ms,tonemap_ms,fxaa_ms,gpu_ms,frame_ms,fps,samples\n";
    for (const auto& variant : cases) {
        cfg = RenderSettings{};
        cfg.timePreset = saved.timePreset;
        if (variant.flag) cfg.*variant.flag = variant.flag == &RenderSettings::enableDoF;
        for (int i=0; i<12; ++i) render();
        glFinish();
        gpu.reset();
        const double start = glfwGetTime();
        for (int i=0; i<frames; ++i) render();
        glFinish();
        const double elapsed = glfwGetTime() - start;
        gpu.collectCompleted();
        checkGL();
        if (gpu.samples != frames) throw std::runtime_error("Incomplete GPU timestamp batch");
        std::cout << "[Ablation] " << variant.name;
        for (double ms : gpu.total) std::cout << ',' << ms/gpu.samples;
        std::cout << ',' << std::accumulate(gpu.total.begin(), gpu.total.end(), 0.)/gpu.samples
                  << ',' << 1000*elapsed/frames << ',' << frames/elapsed << ',' << gpu.samples << '\n';
    }
    gpu.init();
    cfg = saved;
}

void chdirToExecutable() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::filesystem::current_path(std::filesystem::path(buf).parent_path());
#endif
}
}

int Application::run(int argc, char** argv) {
    using namespace Screenshot;
    auto applyScenePreset = [&](const IScene& scene, int index) {
        const auto p = scene.cameraPresets().at(index);
        camera.setPreset(p.target, p.dist, p.yaw, p.pitch, p.follow ? index : -1);
    };
    RenderSettings cfg;
    std::optional<float> temperature, contrast, saturation;
    bool smokeTest = false;
    bool benchmark = false;
    int activeScene = 0;
    bool testSwitch = false;
    CourtyardTour tour;
    float tourAt = -1;
    bool startTour = false, noShafts = false, noWater = false;
    float sampleTime = 0.f;
    int soakSeconds = 0;
    std::filesystem::path probe;
    int viewIndex = 0, debugIndex = 0, timeIndex = 0;
    int winW = 1280, winH = 720;
    bool defaultSize = true;
    std::filesystem::path absKitchenDir;
    std::filesystem::path absCourtyardDir;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--benchmark") benchmark = smokeTest = true;
        else if (a == "--smoke-test") smokeTest = true;
        else if (a == "--capture-probe" && i + 1 < argc) probe = std::filesystem::absolute(argv[++i]);
        else if (a == "--view" && i + 1 < argc) viewIndex = std::clamp(std::atoi(argv[++i]), 1, 5) - 1;
        else if (a == "--debug-view" && i + 1 < argc) debugIndex = std::clamp(std::atoi(argv[++i]), 0, 7);
        else if (a == "--time" && i + 1 < argc) timeIndex = std::clamp(std::atoi(argv[++i]), 0, 2);
        else if (a == "--width" && i + 1 < argc) { defaultSize = false; winW = std::clamp(std::atoi(argv[++i]), 320, 3840); }
        else if (a == "--height" && i + 1 < argc) { defaultSize = false; winH = std::clamp(std::atoi(argv[++i]), 240, 2160); }
        else if (a == "--1080p") { defaultSize = false; winW = 1920; winH = 1080; }
        else if (a == "--weather" && i+1 < argc) {
            const std::string weather = argv[++i];
            if (weather == "snow") cfg.weather = module5::Weather::Snow;
            else if (weather == "fireflies") cfg.weather = module5::Weather::Fireflies;
            else if (weather == "off") cfg.weather = module5::Weather::Off;
            else throw std::invalid_argument("Expected --weather off|fireflies|snow");
        }
        else if (a == "--spotlight" || a == "--lantern") {
            cfg.spotEnabled = true;
            cfg.spotFollowCamera = a == "--lantern";
        }
        else if (a == "--blinn") cfg.usePBR = false;
        else if (a == "--roughness" && i+1 < argc) {
            cfg.pbrMaterialOverride = true;
            cfg.roughness = number(argv[++i], .04f, 1.f);
        }
        else if (a == "--metallic" && i+1 < argc) {
            cfg.pbrMaterialOverride = true;
            cfg.metallic = number(argv[++i], 0.f, 1.f);
        }
        else if (a == "--ibl" && i+1 < argc) cfg.iblStrengthScale = number(argv[++i], 0.f, 3.f);
        else if (a == "--hard-shadow" || a == "--no-soft-shadow") cfg.softShadows = false;
        else if (a == "--dof") cfg.enableDoF = true;
        else if (a == "--grade" && i+1 < argc) {
            const std::string preset = argv[++i];
            if (preset != "1" && preset != "2") throw std::invalid_argument("Expected --grade 1|2");
            cfg.grade(preset == "1" ? 1 : 2);
        }
        else if (a == "--temperature" && i+1 < argc) temperature = number(argv[++i], -1, 1);
        else if (a == "--contrast" && i+1 < argc) contrast = number(argv[++i], .5f, 1.5f);
        else if (a == "--saturation" && i+1 < argc) saturation = number(argv[++i], 0, 2);
        else if (a == "--no-water") noWater = true;
        else if (a == "--sample-time" && i+1 < argc) sampleTime = std::max(0.f,float(std::atof(argv[++i])));
        else if (a == "--soak" && i+1 < argc) soakSeconds = std::clamp(std::atoi(argv[++i]),1,3600);
        else if (a == "--no-shafts") noShafts = true;
        else if (a == "--tour") startTour = true;
        else if (a == "--tour-at" && i+1 < argc) tourAt = std::clamp(float(std::atof(argv[++i])),0.f,60.f);
        else if (a == "--test-switch") testSwitch = smokeTest = true;
        else if (a == "--scene" && i + 1 < argc) {
            std::string sc = argv[++i];
            if (sc != "kitchen" && sc != "courtyard") {
                std::cerr << "Unknown scene: " << sc << "\n";
                return 1;
            }
            activeScene = sc == "kitchen" ? 1 : 0;
        } else if (a == "--capture-gallery" && i + 1 < argc) {
            absKitchenDir = std::filesystem::absolute(argv[++i]);
        } else if (a == "--capture-courtyard" && i + 1 < argc) {
            absCourtyardDir = std::filesystem::absolute(argv[++i]);
        } else {
            std::cerr << "Unknown or incomplete argument: " << a << "\n";
            return 1;
        }
    }
    if (!absKitchenDir.empty()) activeScene = 1;
    if (!absCourtyardDir.empty()) activeScene = 0;
    if (soakSeconds && (activeScene || smokeTest || !probe.empty() || !absKitchenDir.empty() || !absCourtyardDir.empty())) {
        std::cerr << "--soak requires a standalone courtyard run.\n";
        return 1;
    }
    const bool headless = soakSeconds || !probe.empty() || smokeTest || !absKitchenDir.empty() || !absCourtyardDir.empty();
    chdirToExecutable();

    Window context(winW, winH, headless, defaultSize);
    GLFWwindow* window = context.handle();
    DebugUI ui(window);
    glfwGetFramebufferSize(window, &winW, &winH);

    const std::string gpuName = (const char*)glGetString(GL_RENDERER);
    std::cout << "[GPU] Active OpenGL Renderer: " << gpuName << "\n";

    Renderer renderer;
    Skybox sky;
    if (!renderer.init(winW, winH) || !sky.init("resources/skybox")) return 2;
    if (temperature) cfg.gradeTemperature = *temperature;
    if (contrast) cfg.gradeContrast = *contrast;
    if (saturation) cfg.gradeSaturation = *saturation;
    cfg.enableShafts = !noShafts;
    cfg.enableWater = !noWater;
    std::vector<std::unique_ptr<IScene>> scenes;
    scenes.push_back(std::make_unique<CourtyardScene>());
    scenes.push_back(std::make_unique<CozyKitchenScene>());
    std::vector<bool> initialized(scenes.size(), false);
    IScene* current = nullptr;
    auto activate = [&](int idx) {
        auto& next = *scenes.at(idx);
        if (!initialized[idx] && !next.init()) {
            std::cerr << "Could not load " << next.name() << "\n";
            return false;
        }
        initialized[idx] = true;
        tour.playing = false;
        renderer.timing.reset();
        current = &next;
        activeScene = idx;
        cfg.timePreset = 0;
        next.setTimePreset(0, true);
        applyScenePreset(next, 0);
        camera.validateFly(next.freeFlyBounds(), next.freeFlySpawn());
        std::cout << "[Scene] " << next.name() << "\n";
        return true;
    };
    if (!activate(activeScene)) return 2;
    bool showUi = !soakSeconds;
    auto renderCurrentFrame = [&](int fbw, int fbh, float elapsed) {
        if (camera.trackedPreset >= 0)
            applyScenePreset(*current, camera.trackedPreset);
        if (cfg.spotEnabled) {
            if (cfg.spotFollowCamera) {
                cfg.spotPosition = camera.position();
                cfg.spotDirection = camera.mode == Camera::Mode::FreeFly ? camera.flyForward()
                    : glm::normalize(camera.target - cfg.spotPosition);
            } else {
                const bool courtyard = activeScene == 0;
                cfg.spotPosition = courtyard ? glm::vec3(-2, 5, -1) : glm::vec3(1.8f, 2.8f, 1.9f);
                const auto aim = courtyard ? glm::vec3(0, .6f, 2) : glm::vec3(.25f,.9f,.75f);
                cfg.spotDirection = glm::normalize(aim - cfg.spotPosition);
            }
        }
        auto view = camera.view();
        auto proj = camera.projection(float(fbw) / fbh);
        if (camera.trackedPreset >= 0 && showUi && !headless) {
            // Shift the lens, not the camera, so the clear sight line stays fixed.
            const float shift = ui.subjectOffset();
            const float availableAspect = (1.f - std::abs(shift)) * fbw / fbh;
            const float fit = std::min(1.f, availableAspect);
            proj[0][0] *= fit;
            proj[1][1] *= fit;
            proj[2][0] -= shift;
        }
        auto eye = camera.position();
        auto env = current->environment(cfg.timePreset);
        auto lights = current->pointLights(cfg.timePreset, elapsed);
        renderer.render(view, proj, eye, env, lights, cfg, sky, cfg.timePreset, current->shadowBounds(),
            [&](const Shader& sh, bool bind) { current->drawOpaque(sh, bind); },
            [&](const ForwardLight& light) { current->drawForward(view, proj, eye, env, cfg, light); });
    };

    applyScenePreset(*current, viewIndex);
    cfg.debugView = debugIndex;
    cfg.timePreset = timeIndex;
    current->setTimePreset(timeIndex, true);
    if ((startTour || tourAt >= 0) && activeScene == 0) {
        tour.start(current->cameraPresets(),glfwGetTime());
        tour.sample(camera,std::max(tourAt,0.f));
        tour.playing = startTour;
    }
    if (!probe.empty()) {
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        renderer.resize(w,h);
        current->update(0.f,sampleTime);
        renderCurrentFrame(w,h,sampleTime);
        frameHash(w,h,cfg);
        checkGL();
        return saveFramebufferBmp(probe.string(), w,h) ? 0 : 3;
    }

    // Headless Twilight Courtyard batch capture mode (T06: 5 views x 3 presets + G-Buffer 4-up)
    if (!absCourtyardDir.empty()) {
        std::filesystem::create_directories(absCourtyardDir);
        int fbw = winW, fbh = winH;
        glfwGetFramebufferSize(window, &fbw, &fbh);
        renderer.resize(fbw, fbh);
        const char* presetNames[3] = {"sunset", "morning", "night"};
        float simTime = 0.0f;
        for (int cam = 0; cam < 5; ++cam) {
            applyScenePreset(*current, cam);
            for (int p = 0; p < 3; ++p) {
                cfg.timePreset = p;
                current->setTimePreset(p, true);
                cfg.usePBR = true;
                cfg.debugView = 0;
                for (int w = 0; w < 30; ++w) {
                    simTime += 1.0f / 60.0f;
                    current->update(1.0f / 60.0f, simTime);
                    renderCurrentFrame(fbw, fbh, simTime);
                }
                glFinish();
                std::string fname = "cam" + std::to_string(cam + 1) + "_" + presetNames[p] + ".png";
                std::string outPath = (absCourtyardDir / fname).string();
                if (!saveFramebufferPng(outPath, fbw, fbh)) return 3;
                std::cout << "Captured " << outPath << " (" << fbw << "x" << fbh << ")\n";
            }
        }

        // G-Buffer 2x2 quad at Entrance (cam 1, Sunset): Albedo | Normal / Rough-Metal | Emissive
        applyScenePreset(*current, 0);
        cfg.timePreset = 0;
        current->setTimePreset(0, true);
        cfg.usePBR = true;
        auto captureDebug = [&](int dbg, bool pbr) {
            cfg.debugView = dbg;
            cfg.usePBR = pbr;
            renderCurrentFrame(fbw, fbh, simTime);
            glFinish();
            return readFramebufferRgb(fbw, fbh);
        };
        auto gbQuad = composeQuad2x2(fbw, fbh,
                                     captureDebug(1, true), captureDebug(2, true),
                                     captureDebug(4, true), captureDebug(5, true));
        std::string gbPath = (absCourtyardDir / "gbuffer_quad.png").string();
        if (!saveRgbPng(gbPath, fbw, fbh, gbQuad)) return 3;
        std::cout << "Captured " << gbPath << "\n";

        // Diagnostic 2x2 quad: Shadow | SSAO / PBR Final | Blinn-Phong Final
        auto diagQuad = composeQuad2x2(fbw, fbh,
                                       captureDebug(6, true), captureDebug(7, true),
                                       captureDebug(0, true), captureDebug(0, false));
        std::string diagPath = (absCourtyardDir / "debug_compare_quad.png").string();
        if (!saveRgbPng(diagPath, fbw, fbh, diagQuad)) return 3;
        std::cout << "Captured " << diagPath << "\n";

        // T19: Same-camera, same-exposure split comparisons (Left = ON, Right = OFF) at View 2 (Fountain Sunset)
        applyScenePreset(*current, 1);
        cfg.timePreset = 0;
        current->setTimePreset(0, true);
        cfg.debugView = 0;
        auto captureState = [&](bool pbr, bool ssao, bool shadows, bool shafts, bool water) {
            cfg.usePBR = pbr;
            cfg.enableSSAO = ssao;
            cfg.enableShadows = shadows;
            cfg.enableShafts = shafts;
            cfg.enableWater = water;
            renderCurrentFrame(fbw, fbh, simTime);
            glFinish();
            return readFramebufferRgb(fbw, fbh);
        };
        const auto fullOn     = captureState(true,  true,  true,  true,  true);
        const auto blinnOff   = captureState(false, true,  true,  true,  true);
        const auto ssaoOff    = captureState(true,  false, true,  true,  true);
        const auto shadowOff  = captureState(true,  true,  false, true,  true);
        const auto fxOff      = captureState(true,  true,  true,  false, false);
        auto saveSplit = [&](const char* name, const std::vector<unsigned char>& r) {
            std::string p = (absCourtyardDir / name).string();
            if (!saveRgbPng(p, fbw, fbh, composeSplitLR(fbw, fbh, fullOn, r))) return false;
            std::cout << "Captured " << p << "\n";
            return true;
        };
        if (!saveSplit("compare_pbr_vs_blinn.png", blinnOff)) return 3;
        if (!saveSplit("compare_ssao_on_off.png", ssaoOff)) return 3;
        if (!saveSplit("compare_shadow_on_off.png", shadowOff)) return 3;
        if (!saveSplit("compare_shafts_water_on_off.png", fxOff)) return 3;

        return 0;
    }

    // Headless Cozy Kitchen gallery capture mode
    if (!absKitchenDir.empty()) {
        std::filesystem::create_directories(absKitchenDir);
        int fbw = 1280, fbh = 720;
        glfwGetFramebufferSize(window, &fbw, &fbh);
        renderer.resize(fbw, fbh);
        for (int i = 0; i < 60; ++i) current->update(0.05f, i * 0.05f);

        struct Shot { const char* file; int preset; int cam; bool pbr; int dbg; };
        const Shot shots[] = {
            {"01_sunset_overview_pbr.bmp",   0, 0, true,  0},
            {"02_morning_overview_pbr.bmp",  1, 0, true,  0},
            {"03_night_cozy_pbr.bmp",        2, 0, true,  0},
            {"04_island_closeup.bmp",        0, 1, true,  0},
            {"05_stove_steam_closeup.bmp",   2, 2, true,  0},
            {"06_fox_animated_closeup.bmp",  0, 4, true,  0},
            {"07_sunset_blinn_phong.bmp",    0, 0, false, 0},
            {"08_debug_shadows.bmp",         0, 0, true,  6},
            {"09_debug_normals.bmp",         0, 0, true,  2},
            {"10_debug_ssao.bmp",            0, 0, true,  7},
        };
        for (const auto& s : shots) {
            cfg.timePreset = s.preset;
            cfg.usePBR = s.pbr;
            cfg.debugView = s.dbg;
            applyScenePreset(*current, s.cam);
            renderCurrentFrame(fbw, fbh, 3.0f);
            glFinish();
            std::string outPath = (absKitchenDir / s.file).string();
            if (!saveFramebufferBmp(outPath, fbw, fbh)) return 3;
            std::cout << "Captured " << outPath << "\n";
        }
        return 0;
    }

    double prevTime = glfwGetTime();
    double benchStart = prevTime;
    int frameCount = 0;
    int lap = -1;
    bool completed = false;
    module5::WeatherKey weatherKey;

    bool leftDrag = false, rightDrag = false;
    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = std::min((float)(now - prevTime), 0.05f);
        prevTime = now;
        if (soakSeconds) {
            const double elapsed = now - benchStart;
            const int minute = int(elapsed / CourtyardTour::duration);
            if (minute != lap) {
                lap = minute;
                tour.start(current->cameraPresets(), benchStart + lap*CourtyardTour::duration);
            }
            const int preset = int(elapsed/20) % 3;
            if (cfg.timePreset != preset) {
                cfg.timePreset = preset;
                current->setTimePreset(preset, false);
            }
        }

        glfwPollEvents();
        const bool interactive = !headless;
        // Exercise the real UI and backends on each scene in switch tests.
        const bool drawUI = interactive || (testSwitch && frameCount < 59);
        if (drawUI) ui.beginFrame();
        auto& io = ImGui::GetIO();
        if (interactive) context.setTextInput(io.WantTextInput);
        const bool keyboard = interactive && !io.WantCaptureKeyboard && !io.WantTextInput;
        // The GLFW backend queues both edges, even when a tap fits between frames.
        weatherKey.update(cfg.weather, interactive && ImGui::IsKeyDown(ImGuiKey_F),
                          activeScene == 0, !keyboard);
        if (keyboard) {
            const auto pressed = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, false); };
            if (pressed(ImGuiKey_Escape)) glfwSetWindowShouldClose(window, GLFW_TRUE);
            if (pressed(ImGuiKey_Tab)) showUi = !showUi;
            const auto axis = [](ImGuiKey pos, ImGuiKey neg) {
                return float(ImGui::IsKeyDown(pos)) - float(ImGui::IsKeyDown(neg));
            };
            float fwd = axis(ImGuiKey_W, ImGuiKey_S);
            float rgt = axis(ImGuiKey_D, ImGuiKey_A);
            float up = axis(ImGuiKey_E, ImGuiKey_Q);
            if (activeScene == 0 && pressed(ImGuiKey_C)) {
                if (tour.playing) tour.playing = false;
                else tour.start(current->cameraPresets(), now);
            }
            if (fwd != 0 || rgt != 0 || up != 0) {
                tour.playing = false;
                camera.moveFree(fwd, rgt, up, dt, current->freeFlyBounds());
            }

            for (int k = 0; k < 5; ++k) {
                if (pressed(ImGuiKey(ImGuiKey_1 + k))) {
                    tour.playing = false;
                    applyScenePreset(*current, k);
                }
            }
            if (pressed(ImGuiKey_T)) {
                cfg.timePreset = (cfg.timePreset + 1) % 3;
                current->setTimePreset(cfg.timePreset, false);
            }
        }
        if (interactive) {
            if (io.WantCaptureMouse || !io.MouseDown[0]) leftDrag = false;
            if (io.WantCaptureMouse || !io.MouseDown[1]) rightDrag = false;
            if (!io.WantCaptureMouse) {
                leftDrag |= ImGui::IsMouseClicked(0);
                rightDrag |= ImGui::IsMouseClicked(1);
                if (leftDrag) camera.rotate(io.MouseDelta.x, io.MouseDelta.y);
                if (rightDrag) camera.pan(io.MouseDelta.x, io.MouseDelta.y);
                if (io.MouseWheel != 0) camera.zoom(io.MouseWheel, current->freeFlyBounds());
                if (leftDrag || rightDrag || io.MouseWheel != 0) tour.playing = false;
            }
        }

        if (tour.playing) {
            const float t = float(now - tour.started);
            tour.sample(camera,t);
            if (t >= CourtyardTour::duration) tour.playing = false;
        }
        if (testSwitch && (frameCount == 20 || frameCount == 40)) {
            if (!activate(1 - activeScene)) return 2;
        }
        current->update(dt, (float)now);

        int fbw = 1280, fbh = 720;
        glfwGetFramebufferSize(window, &fbw, &fbh);
        if (fbw > 0 && fbh > 0) {
            renderer.resize(fbw, fbh);
            renderCurrentFrame(fbw, fbh, (float)now);
        }

        if (drawUI) {
            if (showUi) ui.draw(gpuName, renderer, cfg, scenes, activeScene, current,
                                activate, camera, tour, now);
            else ImGui::EndFrame();
        }
        if (smokeTest && !benchmark && frameCount == 59) {
            glFinish();
            unsigned char px[4] = {};
            glReadPixels(fbw/2, fbh/2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
            const double elapsed = std::max(glfwGetTime() - benchStart, 0.001);
            frameHash(fbw, fbh, cfg);
            checkGL();
            std::cout << "RTX Ultra smoke test (scene=" << current->name() << ", res=" << fbw << "x" << fbh
                      << ") OK | 60 frames in " << int(elapsed*1000) << " ms (" << int(60/elapsed)
                      << " FPS) | Center RGB=" << int(px[0]) << "," << int(px[1]) << "," << int(px[2]) << "\n";
            break;
        }
        glfwSwapBuffers(window);

        if (soakSeconds) {
            ++frameCount;
            const GLenum err = glGetError();
            if (err != GL_NO_ERROR) {
                std::cerr << "[Soak] GL error " << err << " at frame " << frameCount << std::endl;
                break;
            }
            const double elapsed = glfwGetTime() - benchStart;
            completed = elapsed >= soakSeconds;
            if (completed || frameCount == 1 || int(elapsed/60) > lap)
                std::cout << "[Soak] " << fbw << "x" << fbh << " elapsed=" << elapsed
                          << " frames=" << frameCount << " GL errors=0"
                          << (completed ? " OK" : "") << std::endl;
            if (completed) break;
            const double delay = now + 1./60. - glfwGetTime();
            if (delay > 0) glfwWaitEventsTimeout(delay);
        }
        if (smokeTest) ++frameCount;
        if (benchmark && frameCount == 60) {
            glFinish();
            renderer.timing.reset();
            benchStart = glfwGetTime();
        }
        if (benchmark && frameCount == 360) {
            glFinish();
            const double seconds = glfwGetTime() - benchStart;
            renderer.timing.collectCompleted();
            const auto& gpu = renderer.timing;
            std::cout << "[Benchmark] " << fbw << "x" << fbh << " 300 frames "
                      << 300/seconds << " FPS, " << seconds*1000/300 << " ms/frame\n";
            std::cout << "[Timing] samples=" << gpu.samples;
            if (gpu.samples) for(int i=0; i<GpuTimer::Count; ++i)
                std::cout << " " << GpuTimer::names[i] << "=" << gpu.total[i]/gpu.samples;
            std::cout << "\n";
            // Freeze pose, particles, camera and time for every variant.
            current->update(0.f, 3.f);
            ablation(cfg, renderer.timing, [&] { renderCurrentFrame(fbw, fbh, 3.f); });
            break;
        }
    }
    checkGL();
    return soakSeconds && !completed ? 4 : 0;
}
