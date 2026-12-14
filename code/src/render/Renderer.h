#pragma once
#include "fx/CourtyardWeather.h"
#include "core/Framebuffer.h"
#include <glad/glad.h>
#include <glm/glm.hpp>

#include "core/Shader.h"
#include "render/GpuTimer.h"
#include <algorithm>
#include <functional>
#include <optional>

struct ShadowFit { glm::vec3 min, max; };
#include <vector>

struct PointLight {
    glm::vec3 position{0.0f};
    glm::vec3 color{1.0f, 0.85f, 0.65f};
    float intensity = 1.5f;
    float radius = 4.0f;
};

struct ForwardLight {
    glm::mat4 lightVP;
    GLuint skyA, skyB, shadow;
};

struct RenderSettings {
    module5::Weather weather = module5::Weather::Off;
    bool spotEnabled = false, spotFollowCamera = false;
    glm::vec3 spotPosition{}, spotDirection{0,-1,0};
    glm::vec3 spotColor{1.f, .95f, .85f};
    float spotIntensity = 38.f, spotRadius = 22.f;
    float spotInnerDeg = 14.f, spotOuterDeg = 30.f;
    bool pbrMaterialOverride = false;
    float roughness = .5f, metallic = 0.f, iblStrengthScale = 1.f;

    bool softShadows = true;    // true = 16-tap rotated Poisson PCF, false = 1-tap hard shadow
    float gradeTemperature = 0.0f;   // -1 (cool / moonlight) .. +1 (warm / golden hour)
    float gradeContrast = 1.0f;      // 0.5 .. 1.5, pivot kept on mid-grey
    float gradeSaturation = 1.0f;    // 0 (monochrome) .. 2 (vivid)
    float vignetteStrength = 1.0f;   // 0 disables, 1 = original 0.10 falloff
    float vignetteRadius = 1.0f;     // >1 pushes darkening toward the frame corners
    bool enableDoF = false;          // cinematic depth of field (opt-in)
    float dofFocusDistance = 6.0f;   // metres
    float dofAperture = 0.6f;        // 0 .. 3, blur amount outside the focal plane
    void grade(int preset) {
        gradeTemperature = preset == 1 ? .45f : preset == 2 ? -.45f : 0.f;
        gradeContrast = preset == 1 ? 1.12f : preset == 2 ? 1.08f : 1.f;
        gradeSaturation = preset == 1 ? 1.15f : preset == 2 ? .9f : 1.f;
        vignetteStrength = vignetteRadius = 1.f;
    }

    bool enableWater = true;
    float rippleStrength = .12f;
    bool enableStainedGlass = true;
    float glassVibrancy = 1.15f;
    int timePreset = 0;         // 0 = Golden Sunset, 1 = Morning, 2 = Cozy Night
    bool usePBR = true;
    bool enableShadows = true;
    bool enableSSAO = true;
    bool enableBloom = true;
    bool enableFXAA = true;
    bool enableShafts = true;
    float shaftStrength = 1.f;
    bool enableSteam = true;
    bool enableSunbeams = true;
    float ssaoRadius = 0.42f;
    float ssaoPower = 1.65f;
    float bloomThreshold = 1.05f;
    float bloomStrength = 0.32f;
    float exposure = 1.15f;
    float sunIntensityScale = 1.0f;
    float indoorLightScale = 1.0f;
    int debugView = 0;          // 0=Final, 1=Albedo, 2=Normal, 3=Pos, 4=Rough/Metal, 5=Emissive, 6=Shadow, 7=SSAO
};

struct EnvironmentLighting {
    glm::vec3 sunDir{-0.78f, 0.36f, -0.50f};
    glm::vec3 sunColor{1.0f, 0.72f, 0.42f};
    float sunIntensity = 3.2f;
    glm::vec3 skyAmbient{0.48f, 0.34f, 0.28f};
    glm::vec3 groundAmbient{0.26f, 0.19f, 0.14f};
    float ambientIntensity = 0.55f;
    float emissiveScale = 1.0f;
    float scattering = 0.f;
    float skyReflectBlend = 0.25f;  // 0.25 warm indoor bounce (Kitchen), ~0.88 open sky (Courtyard)
    glm::vec3 steamTint{1.0f, 0.94f, 0.86f};
    int skyboxPresetA = -1;         // Optional explicit skybox blend pair (<0 uses renderer skyboxPreset)
    int skyboxPresetB = -1;
    float skyboxBlend = 0.0f;
};

inline EnvironmentLighting lerpEnvironment(const EnvironmentLighting& a, const EnvironmentLighting& b, float rawT) {
    float t = std::clamp(rawT, 0.0f, 1.0f);
    t = t * t * (3.0f - 2.0f * t);  // smoothstep
    EnvironmentLighting out;
    glm::vec3 d = glm::mix(glm::normalize(a.sunDir), glm::normalize(b.sunDir), t);
    out.sunDir = (glm::length(d) > 1e-4f) ? glm::normalize(d) : glm::normalize(b.sunDir);
    out.sunColor = glm::mix(a.sunColor, b.sunColor, t);
    out.sunIntensity = glm::mix(a.sunIntensity, b.sunIntensity, t);
    out.skyAmbient = glm::mix(a.skyAmbient, b.skyAmbient, t);
    out.groundAmbient = glm::mix(a.groundAmbient, b.groundAmbient, t);
    out.ambientIntensity = glm::mix(a.ambientIntensity, b.ambientIntensity, t);
    out.emissiveScale = glm::mix(a.emissiveScale, b.emissiveScale, t);
    out.scattering = glm::mix(a.scattering, b.scattering, t);
    out.skyReflectBlend = glm::mix(a.skyReflectBlend, b.skyReflectBlend, t);
    out.steamTint = glm::mix(a.steamTint, b.steamTint, t);
    out.skyboxPresetA = a.skyboxPresetA;
    out.skyboxPresetB = b.skyboxPresetA;
    out.skyboxBlend = t;
    return out;
}

class Skybox;
class SteamSystem;
class AtmosphereFX;

class Renderer {
public:
    ~Renderer();
    GpuTimer timing;
    bool init(int width, int height);
    void resize(int width, int height);

    using DrawSceneFn = std::function<void(const Shader& shader, bool bindMaterials)>;
    using DrawForwardFn = std::function<void(const ForwardLight&)>;

    void render(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
                const EnvironmentLighting& env, const std::vector<PointLight>& pointLights,
                const RenderSettings& cfg, const Skybox& skybox, int skyboxPreset,
                const std::optional<ShadowFit>& bounds,
                const DrawSceneFn& drawScene, const DrawForwardFn& drawForward);

    int width() const { return fbWidth; }
    int height() const { return fbHeight; }

private:
    int fbWidth = 1280, fbHeight = 720;
    static constexpr int kShadowRes = 4096;  // Ultra crisp shadows on RTX 4060

    GLuint quadVao = 0;

    // Shadow Map FBO (4096x4096)
    Framebuffer shadowFbo; GLuint shadowDepthTex = 0;

    // G-Buffer MRT FBO
    Framebuffer gFbo;
    GLuint gPosTex = 0, gNormTex = 0, gAlbedoRoughTex = 0, gEmissiveMetalTex = 0;

    // SSAO + Bilateral Blur FBOs
    Framebuffer ssaoFbo; GLuint ssaoColorTex = 0;
    Framebuffer ssaoBlurFbo; GLuint ssaoBlurTex = 0;
    GLuint ssaoNoiseTex = 0;
    std::vector<glm::vec3> ssaoKernel;

    // HDR + Bright FBO (shares depth via glBlitFramebuffer)
    Framebuffer hdrFbo, depthBlitFbo;
    GLuint hdrDepthTex = 0;
    GLuint hdrColorTex = 0, hdrBrightTex = 0;

    // Ping-pong Bloom FBOs (half resolution)
    Framebuffer pingpongFbo[2];
    GLuint pingpongTex[2] = {0, 0};

    // LDR FBO feeding FXAA pass
    Framebuffer ldrFbo; GLuint ldrColorTex = 0;

    Shader shadowShader;
    Shader gbufferShader;
    Shader ssaoShader;
    Shader ssaoBlurShader;
    Framebuffer shaftFbo; GLuint shaftTex = 0;
    Shader shaftShader;
    Shader lightingShader;
    Shader blurShader;
    Shader postShader;
    Shader fxaaShader;

    void initSsaoResources();
    void createFramebuffers();
};
