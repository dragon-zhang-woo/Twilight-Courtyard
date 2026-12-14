#include "ui/DebugUI.h"
#include <imgui.h>
#include <stdexcept>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

DebugUI::DebugUI(GLFWwindow* window) {

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.Alpha = 0.90f;
    const bool ready = ImGui_ImplGlfw_InitForOpenGL(window, true);
    if (!ready || !ImGui_ImplOpenGL3_Init("#version 330")) {
        if (ready) ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        throw std::runtime_error("ImGui initialization failed");
    }
}

DebugUI::~DebugUI() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void DebugUI::beginFrame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void DebugUI::draw(const std::string& gpuName, Renderer& renderer, RenderSettings& cfg,
                   const std::vector<std::unique_ptr<IScene>>& scenes, int& activeScene,
                   IScene*& current, const std::function<bool(int)>& activate,
                   Camera& camera, CourtyardTour& tour, double now) {
    ImGui::SetNextWindowPos(ImVec2(14, 14), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(340, 640), ImGuiCond_FirstUseEver);
    ImGui::Begin("RTX 4060 OpenGL Studio");
    ImGui::Text("FPS: %.1f (%.2f ms)", ImGui::GetIO().Framerate, 1000.0f / std::max(ImGui::GetIO().Framerate, 1.0f));
    ImGui::TextWrapped("GPU: %s", gpuName.c_str());

    if (ImGui::CollapsingHeader("GPU passes (ms)")) {
        const auto& gpu = renderer.timing;
        if (!gpu.samples) ImGui::TextDisabled(gpu.supported ? "Collecting..." : "Unavailable");
        else {
            double sum = 0;
            for (int i=0; i<GpuTimer::Count; ++i) {
                ImGui::Text("%-12s %6.3f", GpuTimer::names[i], gpu.smooth[i]);
                sum += gpu.smooth[i];
            }
            ImGui::Text("GPU total    %6.3f",sum);
        }
    }

    if (ImGui::BeginCombo("Scene", current->name())) {
        for (int i = 0; i < int(scenes.size()); ++i) {
            if (ImGui::Selectable(scenes[i]->name(), i == activeScene) && i != activeScene)
                activate(i);
        }
        ImGui::EndCombo();
    }
    ImGui::TextDisabled("TAB: UI | 1-5: views | T: time | Drag/Wheel");
    if (activeScene == 0) {
        if (ImGui::Button(tour.playing ? "Stop tour [C]" : "Play 60s tour [C]")) {
            if (tour.playing) tour.playing = false;
            else tour.start(current->cameraPresets(), now);
        }
        if (tour.playing) ImGui::ProgressBar(float(now-tour.started)/CourtyardTour::duration);
    }
    if (ImGui::CollapsingHeader("Atmosphere", ImGuiTreeNodeFlags_DefaultOpen)) {
        const char* presets[] = {"Sunset", "Morning", "Night"};
        if (ImGui::Combo("Time", &cfg.timePreset, presets, 3)) {
            current->setTimePreset(cfg.timePreset, false);
        }
        ImGui::SliderFloat("Key light", &cfg.sunIntensityScale, 0.0f, 2.5f);
        ImGui::SliderFloat("Point lights", &cfg.indoorLightScale, 0.0f, 2.5f);
    }
    current->onGui(cfg);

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
        bool isFly = (camera.mode == Camera::Mode::FreeFly);
        if (ImGui::Button(isFly ? "Mode: Free-Fly (WASD/QE)" : "Mode: Orbit (Drag/Wheel)")) {
            tour.playing = false;
            camera.toggleMode();
        }
        const auto list = current->cameraPresets();
        for (int i = 0; i < 5; ++i) {
            if (ImGui::Button(list[i].name)) {
                tour.playing = false;
                const auto& p = list[i];
                camera.setPreset(p.target,p.dist,p.yaw,p.pitch);
            }
        }
    }

    ImGui::End();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}
