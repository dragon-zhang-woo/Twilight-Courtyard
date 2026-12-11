#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include "Camera.h"
#include "CourtyardTour.h"
#include "CourtyardScene.h"
#include "Skybox.h"
#include <memory>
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
bool gScrolled = false;
bool gRightDrag = false;
double gLastX = 0.0, gLastY = 0.0;

void chdirToExecutable() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::filesystem::current_path(std::filesystem::path(buf).parent_path());
#endif
}

void applyScenePreset(const IScene& scene, int i) {
    const auto p = scene.cameraPresets().at(i);
    gCamera.setPreset(p.target, p.dist, p.yaw, p.pitch);
}

std::vector<unsigned char> readFramebufferRgb(int w, int h) {
    std::vector<unsigned char> rgb((size_t)w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
    return rgb;
}

bool saveRgbPng(const std::string& path, int w, int h, const std::vector<unsigned char>& rgbBottomUp) {
    auto writeBe32 = [](std::vector<unsigned char>& dst, uint32_t v) {
        dst.push_back((unsigned char)((v >> 24) & 0xFF));
        dst.push_back((unsigned char)((v >> 16) & 0xFF));
        dst.push_back((unsigned char)((v >> 8) & 0xFF));
        dst.push_back((unsigned char)(v & 0xFF));
    };
    auto crc32 = [](const unsigned char* data, size_t len) -> uint32_t {
        uint32_t c = 0xFFFFFFFFu;
        for (size_t i = 0; i < len; ++i) {
            c ^= data[i];
            for (int k = 0; k < 8; ++k) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        }
        return c ^ 0xFFFFFFFFu;
    };
    auto appendChunk = [&](std::vector<unsigned char>& out, const char tag[4], const std::vector<unsigned char>& payload) {
        writeBe32(out, (uint32_t)payload.size());
        const size_t tagPos = out.size();
        out.insert(out.end(), tag, tag + 4);
        out.insert(out.end(), payload.begin(), payload.end());
        writeBe32(out, crc32(out.data() + tagPos, 4 + payload.size()));
    };

    const size_t rowBytes = (size_t)w * 3 + 1;
    std::vector<unsigned char> raw(rowBytes * (size_t)h);
    for (int y = 0; y < h; ++y) {
        const int srcY = h - 1 - y;
        unsigned char* dst = raw.data() + (size_t)y * rowBytes;
        dst[0] = 0;  // PNG filter type 0 (None)
        std::memcpy(dst + 1, rgbBottomUp.data() + (size_t)srcY * w * 3, (size_t)w * 3);
    }

    // Wrap scanlines in RFC 1950 zlib stream with uncompressed DEFLATE stored blocks.
    uint32_t s1 = 1, s2 = 0;
    for (unsigned char b : raw) {
        s1 = (s1 + b) % 65521u;
        s2 = (s2 + s1) % 65521u;
    }
    const uint32_t adler = (s2 << 16) | s1;

    std::vector<unsigned char> zdata;
    zdata.reserve(raw.size() + (raw.size() / 65535 + 1) * 5 + 6);
    zdata.push_back(0x78);
    zdata.push_back(0x01);
    size_t off = 0;
    while (off < raw.size()) {
        const size_t chunk = std::min<size_t>(65535, raw.size() - off);
        const bool last = (off + chunk == raw.size());
        zdata.push_back(last ? 0x01 : 0x00);
        const uint16_t len = (uint16_t)chunk;
        const uint16_t nlen = (uint16_t)(~len);
        zdata.push_back((unsigned char)(len & 0xFF));
        zdata.push_back((unsigned char)((len >> 8) & 0xFF));
        zdata.push_back((unsigned char)(nlen & 0xFF));
        zdata.push_back((unsigned char)((nlen >> 8) & 0xFF));
        zdata.insert(zdata.end(), raw.begin() + (ptrdiff_t)off, raw.begin() + (ptrdiff_t)(off + chunk));
        off += chunk;
    }
    writeBe32(zdata, adler);

    std::vector<unsigned char> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    std::vector<unsigned char> ihdr;
    writeBe32(ihdr, (uint32_t)w);
    writeBe32(ihdr, (uint32_t)h);
    ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});  // 8-bit RGB
    appendChunk(png, "IHDR", ihdr);
    appendChunk(png, "IDAT", zdata);
    appendChunk(png, "IEND", {});

    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(png.data()), (std::streamsize)png.size());
    return (bool)out;
}

bool saveFramebufferPng(const std::string& path, int w, int h) {
    return saveRgbPng(path, w, h, readFramebufferRgb(w, h));
}

std::vector<unsigned char> composeQuad2x2(int w, int h,
                                          const std::vector<unsigned char>& tl,
                                          const std::vector<unsigned char>& tr,
                                          const std::vector<unsigned char>& bl,
                                          const std::vector<unsigned char>& br) {
    const int hw = w / 2, hh = h / 2;
    std::vector<unsigned char> out((size_t)w * h * 3, 0);
    auto blitHalf = [&](const std::vector<unsigned char>& src, int ox, int oy) {
        for (int y = 0; y < hh; ++y) {
            for (int x = 0; x < hw; ++x) {
                int sx = x * 2, sy = y * 2;
                int sum[3] = {0, 0, 0};
                for (int dy = 0; dy < 2; ++dy) {
                    for (int dx = 0; dx < 2; ++dx) {
                        size_t si = ((size_t)(sy + dy) * w + (sx + dx)) * 3;
                        sum[0] += src[si + 0];
                        sum[1] += src[si + 1];
                        sum[2] += src[si + 2];
                    }
                }
                size_t di = ((size_t)(oy + y) * w + (ox + x)) * 3;
                out[di + 0] = (unsigned char)(sum[0] / 4);
                out[di + 1] = (unsigned char)(sum[1] / 4);
                out[di + 2] = (unsigned char)(sum[2] / 4);
            }
        }
    };
    // Bottom-up framebuffer coordinates: top row sits at oy = hh, bottom row at oy = 0.
    blitHalf(tl, 0, hh);
    blitHalf(tr, hw, hh);
    blitHalf(bl, 0, 0);
    blitHalf(br, hw, 0);
    return out;
}

std::vector<unsigned char> composeSplitLR(int w, int h,
                                          const std::vector<unsigned char>& left,
                                          const std::vector<unsigned char>& right) {
    std::vector<unsigned char> out((size_t)w * h * 3, 0);
    const int mid = w / 2;
    for (int y = 0; y < h; ++y) {
        const size_t row = (size_t)y * w * 3;
        std::memcpy(out.data() + row, left.data() + row, (size_t)mid * 3);
        std::memcpy(out.data() + row + (size_t)mid * 3, right.data() + row + (size_t)mid * 3, (size_t)(w - mid) * 3);
        for (int dx = -1; dx <= 1; ++dx) {
            int cx = std::clamp(mid + dx, 0, w - 1);
            out[row + (size_t)cx * 3 + 0] = 245;
            out[row + (size_t)cx * 3 + 1] = 245;
            out[row + (size_t)cx * 3 + 2] = 245;
        }
    }
    return out;
}

bool saveFramebufferBmp(const std::string& path, int w, int h) {
    std::vector<unsigned char> rgb = readFramebufferRgb(w, h);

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
        else if (a == "--width" && i + 1 < argc) winW = std::clamp(std::atoi(argv[++i]), 320, 3840);
        else if (a == "--height" && i + 1 < argc) winH = std::clamp(std::atoi(argv[++i]), 240, 2160);
        else if (a == "--1080p") { winW = 1920; winH = 1080; }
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

    if (!glfwInit()) { std::cerr << "glfwInit failed\n"; return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    if (headless) {
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
        glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    }

    GLFWwindow* window = glfwCreateWindow(winW, winH, "Twilight Courtyard | Cozy Kitchen - OpenGL 3.3", nullptr, nullptr);
    if (!window) { std::cerr << "glfwCreateWindow failed\n"; glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(headless ? 0 : 1);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cerr << "GLAD init failed\n"; return 1; }

    glfwSetScrollCallback(window, [](GLFWwindow*, double, double y) {
        if (!ImGui::GetIO().WantCaptureMouse) { gScrolled = true; gCamera.zoom((float)y); }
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
    Skybox sky;
    if (!renderer.init(winW, winH) || !sky.init("resources/skybox")) return 2;
    RenderSettings cfg;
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
        std::cout << "[Scene] " << next.name() << "\n";
        return true;
    };
    if (!activate(activeScene)) return 2;
    auto renderCurrentFrame = [&](int fbw, int fbh, float elapsed) {
        auto view = gCamera.view();
        auto proj = gCamera.projection(float(fbw) / fbh);
        auto eye = gCamera.position();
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
        tour.sample(gCamera,std::max(tourAt,0.f));
        tour.playing = startTour;
    }
    if (!probe.empty()) {
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        renderer.resize(w,h);
        current->update(0.f,sampleTime);
        renderCurrentFrame(w,h,sampleTime);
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

        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        renderer.timing.shutdown();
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
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        renderer.timing.shutdown();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 0;
    }

    double prevTime = glfwGetTime();
    double benchStart = prevTime;
    int frameCount = 0;
    bool showUi = !soakSeconds;
    int lap = -1;
    bool completed = false;
    bool prevTab = false;
    bool prevTKey = false, prevCKey = false;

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
            bool cDown = glfwGetKey(window, GLFW_KEY_C) == GLFW_PRESS;
            if (activeScene == 0 && cDown && !prevCKey) {
                if (tour.playing) tour.playing = false;
                else tour.start(current->cameraPresets(), now);
            }
            prevCKey = cDown;
            if (fwd != 0 || rgt != 0 || up != 0) {
                tour.playing = false;
                gCamera.moveFree(fwd, rgt, up, dt);
            }

            for (int k = 0; k < 5; ++k) {
                if (glfwGetKey(window, GLFW_KEY_1 + k) == GLFW_PRESS) {
                    tour.playing = false;
                    applyScenePreset(*current, k);
                }
            }
            bool tDown = glfwGetKey(window, GLFW_KEY_T) == GLFW_PRESS;
            if (tDown && !prevTKey) {
                cfg.timePreset = (cfg.timePreset + 1) % 3;
                current->setTimePreset(cfg.timePreset, false);
            }
            prevTKey = tDown;
        }

        if (gLeftDrag || gRightDrag || gScrolled) tour.playing = false;
        gScrolled = false;
        if (tour.playing) {
            const float t = float(now - tour.started);
            tour.sample(gCamera,t);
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

        if (showUi && !smokeTest) {
            ImGui_ImplOpenGL3_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();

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
                bool isFly = (gCamera.mode == Camera::Mode::FreeFly);
                if (ImGui::Button(isFly ? "Mode: Free-Fly (WASD/QE)" : "Mode: Orbit (Drag/Wheel)")) {
                    tour.playing = false;
                    gCamera.toggleMode();
                }
                const auto list = current->cameraPresets();
                for (int i = 0; i < 5; ++i) {
                    if (ImGui::Button(list[i].name)) {
                        tour.playing = false;
                        applyScenePreset(*current, i);
                    }
                }
            }

            ImGui::End();
            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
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
            const auto& gpu = renderer.timing;
            std::cout << "[Benchmark] " << fbw << "x" << fbh << " 300 frames "
                      << 300/seconds << " FPS, " << seconds*1000/300 << " ms/frame\n";
            std::cout << "[Timing] samples=" << gpu.samples;
            if (gpu.samples) for(int i=0; i<GpuTimer::Count; ++i)
                std::cout << " " << GpuTimer::names[i] << "=" << gpu.total[i]/gpu.samples;
            std::cout << "\n";
            break;
        }
        if (smokeTest && !benchmark && frameCount >= 60) {
            glFinish();
            unsigned char px[4] = {};
            glReadPixels(fbw / 2, fbh / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
            double elapsed = std::max(glfwGetTime() - benchStart, 0.001);
            std::cout << "RTX Ultra smoke test (scene=" << current->name() << ", res=" << fbw << "x" << fbh << ") OK | 60 frames in "
                      << (int)(elapsed * 1000.0) << " ms (" << (int)(60.0 / elapsed) << " FPS) | Center RGB="
                      << (int)px[0] << "," << (int)px[1] << "," << (int)px[2] << "\n";
            break;
        }
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    renderer.timing.shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    return soakSeconds && !completed ? 4 : 0;
}
