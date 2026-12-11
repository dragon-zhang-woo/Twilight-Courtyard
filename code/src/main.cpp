// OpenGL 3.3+ RTX Ultra Deferred PBR Multi-Scene Renderer
// Active Scenes:
//   0. Cyberpunk: Edgerunners - David & Lucy on the Moon Gazing at Earth (Default)
//   1. Cozy Kitchen (L-shaped Warm Kitchen Diorama)
// Pipeline: Force RTX 4060 (NvOptimusEnablement), 4096px Poisson Soft Shadows,
//           Deferred MRT G-Buffer, Full-Res 32x SSAO + Bilateral Blur,
//           Cook-Torrance PBR / Blinn-Phong toggle, Assimp Static & Skeletal Animation,
//           Multi-layer Rotating NASA Earth + Rayleigh Atmosphere Halo,
//           HDR + 10-pass Bloom + ACES Tone Mapping + FXAA + ImGui Studio Controls.
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include "Camera.h"
#include "MoonScene.h"
#include "Renderer.h"
#include "Scene.h"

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
// Force Windows Optimus / PowerXpress laptops to ALWAYS run on the discrete RTX 4060 GPU!
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

namespace {

Camera gCamera;
bool gLeftDrag = false;
bool gRightDrag = false;
double gLastX = 0.0, gLastY = 0.0;

void chdirToExecutable() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::filesystem::current_path(std::filesystem::path(buf).parent_path());
#endif
}

struct CameraPreset {
    const char* name;
    glm::vec3 target;
    float dist;
    float yaw;
    float pitch;
};

// Scene 0: Edgerunners Moon Presets
const CameraPreset kMoonPresets[] = {
    {"1. Iconic Earthrise (Ref)", { 0.00f, 0.56f, -0.05f}, 2.65f,  90.0f,  9.5f},
    {"2. David & Lucy Close-up",  { 0.00f, 0.55f,  0.02f}, 1.72f,  90.0f, 11.0f},
    {"3. Side Silhouette",        { 0.00f, 0.45f, -0.08f}, 2.50f,  34.0f, 12.0f},
    {"4. Front Face Portrait",    { 0.02f, 0.66f, -0.06f}, 1.38f, -90.0f, 10.0f},
    {"5. Wide Lunar Vista",       { 0.00f, 0.65f, -0.60f}, 4.85f,  98.0f, 16.0f},
};

// Scene 1: Cozy Kitchen Presets
const CameraPreset kKitchenPresets[] = {
    {"1. Cozy Overview",   { 0.05f, 1.05f, -0.35f}, 6.1f,  39.0f, 23.0f},
    {"2. Island & Candle", { 0.25f, 0.98f,  0.75f}, 2.4f,  52.0f, 18.0f},
    {"3. Stove & Steam",   { 0.20f, 1.20f, -2.15f}, 2.5f,  68.0f, 14.0f},
    {"4. Window & Sink",   {-2.10f, 1.25f,  0.15f}, 3.0f,  15.0f, 16.0f},
    {"5. Animated Fox",    { 0.00f, 0.35f,  0.60f}, 2.1f,  18.0f, 22.0f},
};

void applyScenePreset(int activeScene, int idx, const CozyKitchenScene& kitchen) {
    idx = std::clamp(idx, 0, 4);
    if (activeScene == 0) {
        const auto& p = kMoonPresets[idx];
        gCamera.setPreset(p.target, p.dist, p.yaw, p.pitch);
    } else {
        const auto& p = kKitchenPresets[idx];
        glm::vec3 tgt = (idx == 4) ? (kitchen.foxWorldPos() + glm::vec3(0, 0.28f, 0)) : p.target;
        gCamera.setPreset(tgt, p.dist, p.yaw, p.pitch);
    }
}

bool saveFramebufferBmp(const std::string& path, int w, int h) {
    std::vector<unsigned char> rgb((size_t)w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());

    const int rowStride = (w * 3 + 3) & ~3;
    const uint32_t imgSize = (uint32_t)rowStride * (uint32_t)h;
    const uint32_t fileSize = 54 + imgSize;

    unsigned char hdr[54] = {};
    hdr[0] = 'B'; hdr[1] = 'M';
    std::memcpy(hdr + 2, &fileSize, 4);
    uint32_t dataOff = 54, dibSize = 40;
    uint16_t planes = 1, bpp = 24;
    std::memcpy(hdr + 10, &dataOff, 4);
    std::memcpy(hdr + 14, &dibSize, 4);
    std::memcpy(hdr + 18, &w, 4);
    std::memcpy(hdr + 22, &h, 4);
    std::memcpy(hdr + 26, &planes, 2);
    std::memcpy(hdr + 28, &bpp, 2);
    std::memcpy(hdr + 34, &imgSize, 4);

    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(hdr), 54);
    std::vector<unsigned char> row(rowStride, 0);
    for (int y = 0; y < h; ++y) {
        const unsigned char* src = rgb.data() + (size_t)y * w * 3;
        for (int x = 0; x < w; ++x) {
            row[x * 3 + 0] = src[x * 3 + 2];
            row[x * 3 + 1] = src[x * 3 + 1];
            row[x * 3 + 2] = src[x * 3 + 0];
        }
        out.write(reinterpret_cast<const char*>(row.data()), rowStride);
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    bool smokeTest = false;
    int activeScene = 0;  // 0 = Moon (David & Lucy), 1 = Cozy Kitchen
    std::string captureKitchenDir;
    std::string captureMoonDir;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--smoke-test") smokeTest = true;
        if (a == "--scene" && i + 1 < argc) {
            std::string sc = argv[++i];
            activeScene = (sc == "kitchen") ? 1 : 0;
        }
        if (a == "--capture-gallery" && i + 1 < argc) captureKitchenDir = argv[++i];
        if (a == "--capture-moon" && i + 1 < argc) captureMoonDir = argv[++i];
    }
    const bool headless = smokeTest || !captureKitchenDir.empty() || !captureMoonDir.empty();

    std::filesystem::path absKitchenDir, absMoonDir;
    if (!captureKitchenDir.empty()) absKitchenDir = std::filesystem::absolute(captureKitchenDir);
    if (!captureMoonDir.empty()) absMoonDir = std::filesystem::absolute(captureMoonDir);
    chdirToExecutable();

    if (!glfwInit()) { std::cerr << "glfwInit failed\n"; return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    if (headless) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "RTX 4060 OpenGL 3.3 Studio - Edgerunners Moon & Cozy Kitchen", nullptr, nullptr);
    if (!window) { std::cerr << "glfwCreateWindow failed\n"; glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(headless ? 0 : 1);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cerr << "GLAD init failed\n"; return 1; }

    glfwSetScrollCallback(window, [](GLFWwindow*, double, double y) {
        if (!ImGui::GetIO().WantCaptureMouse) gCamera.zoom((float)y);
    });
    glfwSetMouseButtonCallback(window, [](GLFWwindow* w, int button, int action, int) {
        if (ImGui::GetIO().WantCaptureMouse) {
            if (action == GLFW_RELEASE) { gLeftDrag = false; gRightDrag = false; }
            return;
        }
        if (button == GLFW_MOUSE_BUTTON_LEFT) gLeftDrag = (action == GLFW_PRESS);
        if (button == GLFW_MOUSE_BUTTON_RIGHT) gRightDrag = (action == GLFW_PRESS);
        glfwGetCursorPos(w, &gLastX, &gLastY);
    });
    glfwSetCursorPosCallback(window, [](GLFWwindow*, double x, double y) {
        float dx = (float)(x - gLastX), dy = (float)(y - gLastY);
        gLastX = x; gLastY = y;
        if (gLeftDrag) gCamera.rotate(dx, dy);
        if (gRightDrag) gCamera.pan(dx, dy);
    });

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.Alpha = 0.90f;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    const std::string gpuName = (const char*)glGetString(GL_RENDERER);
    std::cout << "[GPU] Active OpenGL Renderer: " << gpuName << "\n";

    Renderer renderer;
    CozyKitchenScene kitchen;
    MoonScene moon;
    if (!renderer.init(1280, 720) || !kitchen.init() || !moon.init()) {
        std::cerr << "Initialization failed!\n";
        return 2;
    }

    RenderSettings cfg;
    applyScenePreset(activeScene, 0, kitchen);

    auto renderCurrentFrame = [&](int sceneIdx, int fbw, int fbh, float elapsed) {
        glm::mat4 view = gCamera.view();
        glm::mat4 proj = gCamera.projection((float)fbw / fbh);
        glm::vec3 camPos = gCamera.position();

        if (sceneIdx == 0) {
            auto env = moon.buildEnvironment(cfg.timePreset);
            auto lights = moon.buildPointLights(cfg.timePreset, elapsed);
            renderer.render(
                view, proj, camPos, env, lights, cfg, kitchen.skybox(), /*space skybox*/ 3,
                [&](const Shader& sh, bool bindMat) { moon.drawOpaque(sh, bindMat); },
                [&]() { moon.drawForward(view, proj, camPos, cfg.timePreset, cfg.bloomThreshold); });
        } else {
            auto env = kitchen.buildEnvironment(cfg.timePreset);
            auto lights = kitchen.buildPointLights(cfg.timePreset, elapsed);
            renderer.render(
                view, proj, camPos, env, lights, cfg, kitchen.skybox(), cfg.timePreset,
                [&](const Shader& sh, bool bindMat) { kitchen.draw(sh, bindMat); },
                [&]() {
                    if (cfg.enableSunbeams)
                        kitchen.atmosphere().draw(view, proj, camPos, glm::normalize(env.sunDir), env.sunColor, cfg.timePreset);
                    if (cfg.enableSteam)
                        kitchen.steam().draw(view, proj, env.steamTint);
                });
        }
    };

    // Headless Moon gallery capture mode
    if (!absMoonDir.empty()) {
        std::filesystem::create_directories(absMoonDir);
        int fbw = 1280, fbh = 720;
        glfwGetFramebufferSize(window, &fbw, &fbh);
        renderer.resize(fbw, fbh);

        // Advance to t=5.4s (when David & Lucy turn softly toward each other!) and t=1.2s (gazing at Earth)
        struct MoonShot { const char* file; int mood; int cam; bool plaque; bool pbr; int dbg; float simTime; };
        const MoonShot shots[] = {
            {"01_moon_iconic_earthrise.bmp", 0, 0, true,  true,  0, 1.0f},
            {"02_moon_gazing_each_other.bmp",0, 1, true,  true,  0, 5.6f},
            {"03_moon_bd_memory.bmp",        1, 0, true,  true,  0, 1.0f},
            {"04_moon_eclipse_lights.bmp",   2, 0, true,  true,  0, 1.0f},
            {"05_moon_side_silhouette.bmp",  0, 2, true,  true,  0, 5.6f},
            {"06_moon_pure_lunar_vista.bmp", 0, 4, false, true,  0, 1.0f},
            {"07_moon_front_earthshine.bmp", 0, 3, true,  true,  0, 1.0f},
            {"08_moon_debug_ssao.bmp",       0, 0, true,  true,  7, 1.0f},
        };
        for (const auto& s : shots) {
            cfg.timePreset = s.mood;
            cfg.usePBR = s.pbr;
            cfg.debugView = s.dbg;
            moon.showCollectorPlaque = s.plaque;
            // Reset animation to exact timestamp (handles both built-in and custom HQ skeletons!)
            moon.davidAnimator().playClip(0, true);
            moon.lucyAnimator().playClip(0, true);
            moon.resetCustomAnims();
            moon.update(s.simTime, s.simTime);
            applyScenePreset(0, s.cam, kitchen);
            renderCurrentFrame(0, fbw, fbh, s.simTime);
            glFinish();
            std::string outPath = (absMoonDir / s.file).string();
            saveFramebufferBmp(outPath, fbw, fbh);
            std::cout << "Captured " << outPath << "\n";
        }
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 0;
    }

    // Headless Cozy Kitchen gallery capture mode
    if (!absKitchenDir.empty()) {
        std::filesystem::create_directories(absKitchenDir);
        int fbw = 1280, fbh = 720;
        glfwGetFramebufferSize(window, &fbw, &fbh);
        renderer.resize(fbw, fbh);
        for (int i = 0; i < 60; ++i) kitchen.update(0.05f, i * 0.05f);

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
            applyScenePreset(1, s.cam, kitchen);
            renderCurrentFrame(1, fbw, fbh, 3.0f);
            glFinish();
            std::string outPath = (absKitchenDir / s.file).string();
            saveFramebufferBmp(outPath, fbw, fbh);
            std::cout << "Captured " << outPath << "\n";
        }
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 0;
    }

    double prevTime = glfwGetTime();
    const double benchStart = prevTime;
    int frameCount = 0;
    bool showUi = true;
    bool prevTab = false;

    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = std::min((float)(now - prevTime), 0.05f);
        prevTime = now;

        glfwPollEvents();
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, GLFW_TRUE);

        bool tabDown = glfwGetKey(window, GLFW_KEY_TAB) == GLFW_PRESS;
        if (tabDown && !prevTab) showUi = !showUi;
        prevTab = tabDown;

        if (!ImGui::GetIO().WantCaptureKeyboard) {
            float fwd = (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS ? 1.0f : 0.0f) -
                        (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS ? 1.0f : 0.0f);
            float rgt = (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS ? 1.0f : 0.0f) -
                        (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS ? 1.0f : 0.0f);
            float up  = (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS ? 1.0f : 0.0f) -
                        (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS ? 1.0f : 0.0f);
            if (fwd != 0 || rgt != 0 || up != 0) gCamera.moveFree(fwd, rgt, up, dt);

            for (int k = 0; k < 5; ++k) {
                if (glfwGetKey(window, GLFW_KEY_1 + k) == GLFW_PRESS) applyScenePreset(activeScene, k, kitchen);
            }
        }

        if (activeScene == 0) moon.update(dt, (float)now);
        else kitchen.update(dt, (float)now);

        int fbw = 1280, fbh = 720;
        glfwGetFramebufferSize(window, &fbw, &fbh);
        if (fbw > 0 && fbh > 0) {
            renderer.resize(fbw, fbh);
            renderCurrentFrame(activeScene, fbw, fbh, (float)now);
        }

        if (showUi && !smokeTest) {
            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();

            ImGui::SetNextWindowPos(ImVec2(14, 14), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(340, 640), ImGuiCond_FirstUseEver);
            ImGui::Begin("RTX 4060 OpenGL Studio");
            ImGui::Text("FPS: %.1f (%.2f ms)", ImGui::GetIO().Framerate, 1000.0f / std::max(ImGui::GetIO().Framerate, 1.0f));
            ImGui::TextWrapped("GPU: %s", gpuName.c_str());

            const char* sceneNames[] = {"Moon: David & Lucy (Edgerunners)", "Cozy Kitchen"};
            if (ImGui::Combo("Active Scene", &activeScene, sceneNames, 2)) {
                cfg.timePreset = 0;
                applyScenePreset(activeScene, 0, kitchen);
            }
            ImGui::TextDisabled("TAB: toggle UI | 1-5: views | Drag/Wheel: cam");
            ImGui::Separator();

            if (activeScene == 0) {
                if (ImGui::CollapsingHeader("Edgerunners Moon Controls", ImGuiTreeNodeFlags_DefaultOpen)) {
                    const char* moods[] = {"Stay At Your House (Blue Earthrise)", "Cyberpunk BD Memory", "Lunar Eclipse & City Lights"};
                    ImGui::Combo("Mood Preset", &cfg.timePreset, moods, 3);
                    ImGui::Checkbox("Collector Quote Plinth", &moon.showCollectorPlaque);
                    ImGui::Checkbox("Lunar Stardust & Sparks", &moon.earth().enableStardust);
                    ImGui::Checkbox("Pause David & Lucy Anim", &moon.animPaused);
                    ImGui::SliderFloat("Character Anim Speed", &moon.animSpeed, 0.2f, 2.5f);
                    ImGui::SliderFloat("Earth Spin Speed", &moon.earth().earthSpinSpeed, 0.0f, 0.12f);
                    ImGui::SliderFloat("Cloud Drift Speed", &moon.earth().cloudDriftSpeed, 0.0f, 0.05f);
                }
                if (ImGui::CollapsingHeader("High-Detail Custom Model (Route 1)")) {
                    ImGui::TextWrapped("%s", moon.customStatus.c_str());
                    if (ImGui::Button("Reload Custom HQ GLB")) moon.reloadCustomModels();
                    if (moon.hasCustomCouple || moon.hasCustomSplit) {
                        ImGui::Checkbox("Use Custom HQ Models", &moon.useCustomModels);
                        ImGui::SliderFloat("Yaw Rotate (deg)", &moon.customYawDeg, -180.0f, 180.0f);
                        if (ImGui::Button("0")) moon.customYawDeg = 0.0f;
                        ImGui::SameLine();
                        if (ImGui::Button("90")) moon.customYawDeg = 90.0f;
                        ImGui::SameLine();
                        if (ImGui::Button("180")) moon.customYawDeg = 180.0f;
                        ImGui::SameLine();
                        if (ImGui::Button("-90")) moon.customYawDeg = -90.0f;
                        ImGui::SliderFloat("HQ Scale", &moon.customScale, 0.5f, 2.0f);
                        ImGui::SliderFloat("HQ Height Offset", &moon.customYOffset, -0.35f, 0.35f);
                        if (moon.hasCustomSplit)
                            ImGui::SliderFloat("David-Lucy Spacing", &moon.customSpacing, 0.45f, 1.25f);
                    }
                }
            } else {
                if (ImGui::CollapsingHeader("Atmosphere & Time of Day", ImGuiTreeNodeFlags_DefaultOpen)) {
                    const char* presets[] = {"Golden Sunset", "Sunny Morning", "Cozy Night"};
                    ImGui::Combo("Time Preset", &cfg.timePreset, presets, 3);
                    ImGui::SliderFloat("Sun / Moon", &cfg.sunIntensityScale, 0.0f, 2.5f);
                    ImGui::SliderFloat("Indoor Lights (14)", &cfg.indoorLightScale, 0.0f, 2.5f);
                    ImGui::Checkbox("Window Sunbeams & Dust", &cfg.enableSunbeams);
                    ImGui::Checkbox("Simmering Pot Steam", &cfg.enableSteam);
                }
                if (ImGui::CollapsingHeader("Skeletal Animation (Fox.glb)")) {
                    ImGui::Checkbox("Auto Patrol Kitchen", &kitchen.foxAutoPatrol);
                    ImGui::Checkbox("Pause Animation", &kitchen.foxAnimator().paused);
                    ImGui::SliderFloat("Anim Speed", &kitchen.foxAnimator().speed, 0.2f, 2.5f);
                    if (!kitchen.foxAutoPatrol && kitchen.foxAnimator().clipCount() > 0) {
                        const char* clipLabels[] = {"Survey", "Walk", "Run"};
                        ImGui::Combo("Clip", &kitchen.foxManualClip, clipLabels, std::min(kitchen.foxAnimator().clipCount(), 3));
                    }
                }
            }

            if (ImGui::CollapsingHeader("RTX Ultra Rendering Pipeline", ImGuiTreeNodeFlags_DefaultOpen)) {
                int modelIdx = cfg.usePBR ? 1 : 0;
                if (ImGui::RadioButton("Blinn-Phong", modelIdx == 0)) cfg.usePBR = false;
                ImGui::SameLine();
                if (ImGui::RadioButton("PBR (Cook-Torrance)", modelIdx == 1)) cfg.usePBR = true;

                ImGui::Checkbox("4096px Poisson Soft Shadows", &cfg.enableShadows);
                ImGui::Checkbox("SSAO Contact Occlusion (32x)", &cfg.enableSSAO);
                ImGui::Checkbox("FXAA Anti-Aliasing", &cfg.enableFXAA);
                ImGui::Checkbox("HDR Bloom Glow", &cfg.enableBloom);
                ImGui::SliderFloat("Exposure", &cfg.exposure, 0.4f, 2.4f);
                ImGui::SliderFloat("SSAO Strength", &cfg.ssaoPower, 0.5f, 3.0f);
                ImGui::SliderFloat("Bloom Strength", &cfg.bloomStrength, 0.0f, 1.0f);

                const char* dbgViews[] = {
                    "Final Lit (HDR+ACES+FXAA)", "G-Buffer: Albedo", "G-Buffer: World Normal",
                    "G-Buffer: World Position", "G-Buffer: Roughness / Metallic",
                    "G-Buffer: Emissive", "Shadow Map (4096px)", "SSAO Occlusion Map"
                };
                ImGui::Combo("Debug View", &cfg.debugView, dbgViews, 8);
            }

            if (ImGui::CollapsingHeader("Camera & Presets", ImGuiTreeNodeFlags_DefaultOpen)) {
                bool isFly = (gCamera.mode == Camera::Mode::FreeFly);
                if (ImGui::Button(isFly ? "Mode: Free-Fly (WASD/QE)" : "Mode: Orbit (Drag/Wheel)")) {
                    gCamera.toggleMode();
                }
                const CameraPreset* list = (activeScene == 0) ? kMoonPresets : kKitchenPresets;
                for (int i = 0; i < 5; ++i) {
                    if (ImGui::Button(list[i].name)) applyScenePreset(activeScene, i, kitchen);
                }
            }

            ImGui::End();
            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        }

        glfwSwapBuffers(window);

        if (smokeTest && ++frameCount >= 60) {
            glFinish();
            unsigned char px[4] = {};
            glReadPixels(fbw / 2, fbh / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
            double elapsed = std::max(glfwGetTime() - benchStart, 0.001);
            std::cout << "RTX Ultra smoke test (scene=" << activeScene << ") OK | 60 frames in "
                      << (int)(elapsed * 1000.0) << " ms (" << (int)(60.0 / elapsed) << " FPS) | Center RGB="
                      << (int)px[0] << "," << (int)px[1] << "," << (int)px[2] << "\n";
            break;
        }
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
