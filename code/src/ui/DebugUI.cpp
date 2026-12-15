#include "ui/DebugUI.h"
#include <imgui.h>
#include <stdexcept>
#include <GLFW/glfw3.h>
#include <cmath>
#include <windows.h>
#include <filesystem>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

DebugUI::DebugUI(GLFWwindow* window) : window(window) {

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    // Saved physical pixel dimensions are invalid on a different monitor.
    ImGui::GetIO().IniFilename = nullptr;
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
    float dpi = 1.f;
    glfwGetWindowContentScale(window, &dpi, nullptr);
    dpi = std::max(dpi, 1.f);
    if (std::abs(scale - dpi) > .01f) {
        scale = dpi;
        resetLayout = true;
        auto& style = ImGui::GetStyle();
        style = ImGuiStyle{};
        ImGui::StyleColorsDark();
        style.WindowRounding = 6.f;
        style.FrameRounding = 4.f;
        style.Alpha = .94f;
        style.ScaleAllSizes(scale);

        auto* fonts = ImGui::GetIO().Fonts;
        ImGui_ImplOpenGL3_DestroyFontsTexture();
        fonts->Clear();
        ImFontConfig font;
        font.SizePixels = std::round(18.f * scale);
        // Rasterize the local Windows UI font at native DPI. No font file is shipped.
        wchar_t root[MAX_PATH]{};
        const auto len = GetWindowsDirectoryW(root, MAX_PATH);
        ImFont* uiFont = nullptr;
        if (len && len < MAX_PATH) {
            const auto path = std::filesystem::path(root) / "Fonts" / "segoeui.ttf";
            std::error_code ec;
            if (std::filesystem::is_regular_file(path, ec))
                uiFont = fonts->AddFontFromFileTTF(path.u8string().c_str(), font.SizePixels);
        }
        if (!uiFont) fonts->AddFontDefault(&font);
    }
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void DebugUI::draw(const std::string& gpuName, Renderer& renderer, RenderSettings& cfg,
                   const std::vector<std::unique_ptr<IScene>>& scenes, int& activeScene,
                   IScene*& current, const std::function<bool(int)>& activate,
                   Camera& camera, CourtyardTour& tour, double now) {
    const auto display = ImGui::GetIO().DisplaySize;
    const float pad = 12.f * scale;
    const float width = std::max(1.f, display.x - 2 * pad);
    const float height = std::max(1.f, display.y - 2 * pad);
    ImGui::SetNextWindowSizeConstraints(
        {std::min(380.f * scale, width), std::min(160.f * scale, height)}, {width, height});
    if (resetLayout) {
        ImGui::SetNextWindowPos({pad, pad});
        ImGui::SetNextWindowSize({410.f * scale, std::min(height, 680.f * scale)});
        resetLayout = false;
    }
    ImGui::Begin("RTX 4060 OpenGL Studio", nullptr, ImGuiWindowFlags_HorizontalScrollbar);
    // NDC center of the wider strip beside the panel. A collapsed panel leaves
    // the subject centered. Measure the actual panel so dragging it also works.
    const float left = ImGui::GetWindowPos().x;
    const float right = left + ImGui::GetWindowWidth();
    offset = 0.f;
    if (!ImGui::IsWindowCollapsed() && display.x > 0.f) {
        const float shift = (display.x - right >= left) ? right : left - display.x;
        offset = std::clamp(shift / display.x, -.8f, .8f);
    }
    ImGui::PushItemWidth(std::max(100.f * scale, ImGui::GetContentRegionAvail().x - 165.f * scale));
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
    ImGui::TextWrapped("Tab: UI   /   1-5: views   /   T: time   /   Drag or scroll");
    if (activeScene == 0) {
        int weather = static_cast<int>(cfg.weather);
        if (ImGui::Combo("Weather [F]", &weather, "Off\0Fireflies (192)\0Snow (1024)\0"))
            cfg.weather = static_cast<module5::Weather>(weather);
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
    if (ImGui::CollapsingHeader("Spotlight & lantern")) {
        ImGui::Checkbox("Spotlight", &cfg.spotEnabled);
        ImGui::Checkbox("Follow camera", &cfg.spotFollowCamera);
        ImGui::ColorEdit3("Light tint", &cfg.spotColor.x);
        ImGui::SliderFloat("Intensity", &cfg.spotIntensity, 0, 160, "%.1f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Radius", &cfg.spotRadius, .5f, 40, "%.1f m", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Inner cone", &cfg.spotInnerDeg, 1, cfg.spotOuterDeg-1, "%.1f deg", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Outer cone", &cfg.spotOuterDeg, cfg.spotInnerDeg+1, 89, "%.1f deg", ImGuiSliderFlags_AlwaysClamp);
    }
    if (ImGui::CollapsingHeader("PBR material experiment")) {
        ImGui::Checkbox("Override materials", &cfg.pbrMaterialOverride);
        ImGui::BeginDisabled(!cfg.pbrMaterialOverride);
        ImGui::SliderFloat("Roughness", &cfg.roughness, .04f, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Metallic", &cfg.metallic, 0, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        ImGui::EndDisabled();
        ImGui::SliderFloat("IBL / ambient", &cfg.iblStrengthScale, 0, 3, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        if (ImGui::Button("Reset materials")) {
            cfg.pbrMaterialOverride = false;
            cfg.roughness = .5f;
            cfg.metallic = 0;
            cfg.iblStrengthScale = 1;
        }
    }
    current->onGui(cfg);

    if (ImGui::CollapsingHeader("RTX Ultra Rendering Pipeline", ImGuiTreeNodeFlags_DefaultOpen)) {
        int modelIdx = cfg.usePBR ? 1 : 0;
        if (ImGui::RadioButton("Blinn-Phong", modelIdx == 0)) cfg.usePBR = false;
        ImGui::SameLine();
        if (ImGui::RadioButton("PBR (Cook-Torrance)", modelIdx == 1)) cfg.usePBR = true;

        ImGui::Checkbox("4096px Shadows", &cfg.enableShadows);
        ImGui::Checkbox("Soft shadows (16-tap PCF)", &cfg.softShadows);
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

    if (ImGui::CollapsingHeader("Cinematic Colour Grade (Module 4)")) {
        ImGui::TextDisabled("Neutral default - move a slider to grade");
        ImGui::SliderFloat("Temperature", &cfg.gradeTemperature, -1.0f, 1.0f,
                           "%.2f  (-1 cool / +1 warm)");
        ImGui::SliderFloat("Contrast", &cfg.gradeContrast, 0.5f, 1.5f, "%.2f");
        ImGui::SliderFloat("Saturation", &cfg.gradeSaturation, 0.0f, 2.0f, "%.2f");
        ImGui::SliderFloat("Vignette", &cfg.vignetteStrength, 0.0f, 2.5f, "%.2f");
        ImGui::SliderFloat("Vignette Radius", &cfg.vignetteRadius, 0.7f, 2.2f, "%.2f");
        if (ImGui::Button("Warm")) cfg.grade(1);
        ImGui::SameLine();
        if (ImGui::Button("Cool")) cfg.grade(2);
        ImGui::SameLine();
        if (ImGui::Button("Reset Grade")) cfg.grade(0);
        ImGui::Separator();
        ImGui::Checkbox("Depth of Field", &cfg.enableDoF);
        if (cfg.enableDoF) {
            ImGui::SliderFloat("Focus Distance", &cfg.dofFocusDistance, 0.5f, 25.0f, "%.1f m");
            ImGui::SliderFloat("Aperture", &cfg.dofAperture, 0.0f, 3.0f, "%.2f");
        }
    }

    if (ImGui::CollapsingHeader("Camera & Presets", ImGuiTreeNodeFlags_DefaultOpen)) {
        bool isFly = (camera.mode == Camera::Mode::FreeFly);
        if (ImGui::Button(isFly ? "Mode: Free-Fly (WASD/QE)" : "Mode: Orbit (Drag/Wheel)")) {
            tour.playing = false;
            camera.toggleMode();
            if (camera.mode == Camera::Mode::FreeFly)
                camera.validateFly(current->freeFlyBounds(), current->freeFlySpawn());
        }
        const auto list = current->cameraPresets();
        for (int i = 0; i < 5; ++i) {
            if (ImGui::Button(list[i].name)) {
                tour.playing = false;
                const auto& p = list[i];
                camera.setPreset(p.target, p.dist, p.yaw, p.pitch, p.follow ? i : -1);
            }
        }
    }

    ImGui::PopItemWidth();
    ImGui::End();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}
