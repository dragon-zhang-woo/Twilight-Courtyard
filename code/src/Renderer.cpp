#include "Renderer.h"
#include "AtmosphereFX.h"
#include "Skybox.h"
#include "SteamSystem.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>

namespace {
GLuint makeColorTex(int w, int h, GLenum internalFmt, GLenum fmt, GLenum type, GLenum filter = GL_NEAREST) {
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFmt, w, h, 0, fmt, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}
}  // namespace

void Renderer::initSsaoResources() {
    std::mt19937 rng(2026);
    std::uniform_real_distribution<float> dist01(0.0f, 1.0f);

    ssaoKernel.clear();
    ssaoKernel.reserve(32);
    for (int i = 0; i < 32; ++i) {
        glm::vec3 s(dist01(rng) * 2.0f - 1.0f, dist01(rng) * 2.0f - 1.0f, dist01(rng));
        s = glm::normalize(s) * dist01(rng);
        float scale = (float)i / 32.0f;
        scale = 0.1f + 0.9f * (scale * scale);
        ssaoKernel.push_back(s * scale);
    }

    std::vector<glm::vec3> noise(16);
    for (int i = 0; i < 16; ++i) {
        glm::vec2 n = glm::normalize(glm::vec2(dist01(rng) * 2.0f - 1.0f, dist01(rng) * 2.0f - 1.0f));
        noise[i] = glm::vec3(n * 0.5f + 0.5f, 0.0f);
    }
    glGenTextures(1, &ssaoNoiseTex);
    glBindTexture(GL_TEXTURE_2D, ssaoNoiseTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, 4, 4, 0, GL_RGB, GL_FLOAT, noise.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
}

bool Renderer::init(int width, int height) {
    fbWidth = std::max(width, 64);
    fbHeight = std::max(height, 64);

    if (!shadowShader.load("shaders/shadow_depth.vert", "shaders/shadow_depth.frag")) return false;
    if (!gbufferShader.load("shaders/gbuffer.vert", "shaders/gbuffer.frag")) return false;
    if (!ssaoShader.load("shaders/fullscreen.vert", "shaders/ssao.frag")) return false;
    if (!ssaoBlurShader.load("shaders/fullscreen.vert", "shaders/ssao_blur.frag")) return false;
    if (!shaftShader.load("shaders/fullscreen.vert", "shaders/sun_shafts.frag")) return false;
    if (!lightingShader.load("shaders/fullscreen.vert", "shaders/deferred_lighting.frag")) return false;
    if (!blurShader.load("shaders/fullscreen.vert", "shaders/bloom_blur.frag")) return false;
    if (!postShader.load("shaders/fullscreen.vert", "shaders/post_process.frag")) return false;
    if (!fxaaShader.load("shaders/fullscreen.vert", "shaders/fxaa.frag")) return false;

    timing.init();
    glGenVertexArrays(1, &quadVao);
    initSsaoResources();

    // 4096x4096 Shadow Map FBO
    glGenFramebuffers(1, &shadowFbo);
    glGenTextures(1, &shadowDepthTex);
    glBindTexture(GL_TEXTURE_2D, shadowDepthTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, kShadowRes, kShadowRes, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float border[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);

    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowDepthTex, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    createFramebuffers();

    // Constant sampler bindings
    shadowShader.use();
    shadowShader.setInt("uAlbedoMap", 0);
    gbufferShader.use();
    gbufferShader.setInt("uAlbedoMap", 0);
    gbufferShader.setInt("uNormalMap", 1);
    gbufferShader.setInt("uOrmMap", 2);
    gbufferShader.setInt("uEmissiveMap", 3);

    ssaoShader.use();
    ssaoShader.setInt("gPosition", 0);
    ssaoShader.setInt("gNormal", 1);
    ssaoShader.setInt("uNoiseTex", 2);
    for (int i = 0; i < 32; ++i) {
        ssaoShader.setVec3(("uSamples[" + std::to_string(i) + "]").c_str(), ssaoKernel[i]);
    }

    ssaoBlurShader.use();
    ssaoBlurShader.setInt("uSsaoInput", 0);
    ssaoBlurShader.setInt("gNormal", 1);
    ssaoBlurShader.setInt("gPosition", 2);

    lightingShader.use();
    lightingShader.setInt("gPosition", 0);
    lightingShader.setInt("gNormal", 1);
    lightingShader.setInt("gAlbedoRough", 2);
    lightingShader.setInt("gEmissiveMetal", 3);
    lightingShader.setInt("uShadowMap", 4);
    lightingShader.setInt("uSkybox", 5);
    lightingShader.setInt("uSsaoMap", 6);

    blurShader.use();
    blurShader.setInt("uImage", 0);

    postShader.use();
    postShader.setInt("uHdrBuffer", 0);
    postShader.setInt("uBloomBlur", 1);

    fxaaShader.use();
    fxaaShader.setInt("uLdrInput", 0);

    return true;
}

void Renderer::destroyFramebuffers() {
    auto delFbo = [](GLuint& id) { if (id) { glDeleteFramebuffers(1, &id); id = 0; } };
    auto delTex = [](GLuint& id) { if (id) { glDeleteTextures(1, &id); id = 0; } };
    auto delRbo = [](GLuint& id) { if (id) { glDeleteRenderbuffers(1, &id); id = 0; } };
    delFbo(gFbo);
    delTex(gPosTex); delTex(gNormTex); delTex(gAlbedoRoughTex); delTex(gEmissiveMetalTex);
    delRbo(gDepthRbo);
    delFbo(ssaoFbo); delTex(ssaoColorTex);
    delFbo(ssaoBlurFbo); delTex(ssaoBlurTex);
    delFbo(shaftFbo); delTex(shaftTex);
    delFbo(hdrFbo);
    delTex(hdrColorTex); delTex(hdrBrightTex);
    delRbo(hdrDepthRbo);
    for (int i = 0; i < 2; ++i) { delFbo(pingpongFbo[i]); delTex(pingpongTex[i]); }
    delFbo(ldrFbo); delTex(ldrColorTex);
}

void Renderer::createFramebuffers() {
    destroyFramebuffers();

    // 1. G-Buffer FBO
    glGenFramebuffers(1, &gFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, gFbo);
    // World position must retain sub-centimetre precision across the courtyard.
    gPosTex           = makeColorTex(fbWidth, fbHeight, GL_RGBA32F, GL_RGBA, GL_FLOAT);
    gNormTex          = makeColorTex(fbWidth, fbHeight, GL_RGBA16F, GL_RGBA, GL_FLOAT);
    gAlbedoRoughTex   = makeColorTex(fbWidth, fbHeight, GL_RGBA16F, GL_RGBA, GL_FLOAT);
    gEmissiveMetalTex = makeColorTex(fbWidth, fbHeight, GL_RGBA16F, GL_RGBA, GL_FLOAT);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gPosTex, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, gNormTex, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, gAlbedoRoughTex, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT3, GL_TEXTURE_2D, gEmissiveMetalTex, 0);
    GLenum gDrawBufs[4] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3};
    glDrawBuffers(4, gDrawBufs);

    glGenRenderbuffers(1, &gDepthRbo);
    glBindRenderbuffer(GL_RENDERBUFFER, gDepthRbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, fbWidth, fbHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, gDepthRbo);

    // 2. SSAO + Bilateral Blur FBOs (full resolution on RTX 4060!)
    glGenFramebuffers(1, &ssaoFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, ssaoFbo);
    ssaoColorTex = makeColorTex(fbWidth, fbHeight, GL_R16F, GL_RED, GL_FLOAT, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ssaoColorTex, 0);

    glGenFramebuffers(1, &ssaoBlurFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, ssaoBlurFbo);
    ssaoBlurTex = makeColorTex(fbWidth, fbHeight, GL_R16F, GL_RED, GL_FLOAT, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ssaoBlurTex, 0);

    // Half-resolution scattering and ray length for depth-aware reconstruction.
    glGenFramebuffers(1, &shaftFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, shaftFbo);
    shaftTex = makeColorTex(fbWidth/2, fbHeight/2, GL_RG16F, GL_RG, GL_FLOAT, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, shaftTex, 0);

    // 3. HDR FBO (Color + Bright extraction + Depth)
    glGenFramebuffers(1, &hdrFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, hdrFbo);
    hdrColorTex  = makeColorTex(fbWidth, fbHeight, GL_RGBA16F, GL_RGBA, GL_FLOAT, GL_LINEAR);
    hdrBrightTex = makeColorTex(fbWidth, fbHeight, GL_RGBA16F, GL_RGBA, GL_FLOAT, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, hdrColorTex, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, hdrBrightTex, 0);
    GLenum hdrDrawBufs[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDrawBuffers(2, hdrDrawBufs);

    glGenRenderbuffers(1, &hdrDepthRbo);
    glBindRenderbuffer(GL_RENDERBUFFER, hdrDepthRbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, fbWidth, fbHeight);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, hdrDepthRbo);

    // 4. Ping-Pong Bloom FBOs (half-res)
    int bw = std::max(fbWidth / 2, 32), bh = std::max(fbHeight / 2, 32);
    glGenFramebuffers(2, pingpongFbo);
    for (int i = 0; i < 2; ++i) {
        glBindFramebuffer(GL_FRAMEBUFFER, pingpongFbo[i]);
        pingpongTex[i] = makeColorTex(bw, bh, GL_RGBA16F, GL_RGBA, GL_FLOAT, GL_LINEAR);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pingpongTex[i], 0);
    }

    // 5. LDR FBO feeding FXAA
    glGenFramebuffers(1, &ldrFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, ldrFbo);
    ldrColorTex = makeColorTex(fbWidth, fbHeight, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ldrColorTex, 0);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::resize(int width, int height) {
    width = std::max(width, 64);
    height = std::max(height, 64);
    if (width == fbWidth && height == fbHeight) return;
    fbWidth = width;
    fbHeight = height;
    createFramebuffers();
}

void Renderer::render(const glm::mat4& view, const glm::mat4& proj, const glm::vec3& camPos,
                      const EnvironmentLighting& env, const std::vector<PointLight>& pointLights,
                      const RenderSettings& cfg, const Skybox& skybox, int skyboxPreset,
                      const std::optional<ShadowFit>& bounds,
                      const DrawSceneFn& drawScene, const DrawForwardFn& drawForward) {
    timing.begin();
    // -------------------------------------------------------------------------
    // PASS 1: 4096x4096 Directional Shadow Map (static + skinned geometry)
    // -------------------------------------------------------------------------
    glm::vec3 sunDirN = glm::normalize(env.sunDir);
    glm::vec3 sceneCenter(0.0f, 1.0f, -0.2f);
    glm::mat4 lightView = glm::lookAt(sceneCenter + sunDirN * 11.0f, sceneCenter, glm::vec3(0, 1, 0));
    glm::mat4 lightProj = glm::ortho(-5.4f, 5.4f, -4.6f, 4.6f, 1.0f, 24.0f);
    if (bounds) {
        // Use a world-anchored basis. Translating the camera cannot move the shadow grid.
        const auto& b = *bounds;
        const glm::vec3 center = (b.min + b.max) * 0.5f;
        const glm::vec3 up = std::abs(sunDirN.y) > 0.99f ? glm::vec3(0,0,1) : glm::vec3(0,1,0);
        const glm::vec3 eye = sunDirN * (glm::dot(center, sunDirN) + glm::length(b.max-b.min) + 3.f);
        lightView = glm::lookAt(eye, eye - sunDirN, up);
        glm::vec3 lo(1e9f), hi(-1e9f);
        for (int i = 0; i < 8; ++i) {
            glm::vec4 corner(i&1 ? b.max.x : b.min.x, i&2 ? b.max.y : b.min.y,
                             i&4 ? b.max.z : b.min.z, 1);
            glm::vec3 p(lightView * corner);
            lo = glm::min(lo, p);
            hi = glm::max(hi, p);
        }
        const glm::vec2 extent = glm::vec2(hi-lo) + glm::vec2(0.2f);
        const glm::vec2 texel = extent / float(kShadowRes);
        const glm::vec2 origin = glm::round((glm::vec2(lo) - 0.1f) / texel) * texel;
        lightProj = glm::ortho(origin.x, origin.x+extent.x, origin.y, origin.y+extent.y,
                               -hi.z-2.f, -lo.z+2.f);
    }
    glm::mat4 lightSpaceMatrix = lightProj * lightView;

    glEnable(GL_DEPTH_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
    glViewport(0, 0, kShadowRes, kShadowRes);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.4f, 2.5f);

    shadowShader.use();
    shadowShader.setMat4("uLightSpaceMatrix", lightSpaceMatrix);
    drawScene(shadowShader, false);

    glDisable(GL_POLYGON_OFFSET_FILL);

    timing.end(GpuTimer::Shadow);
    // -------------------------------------------------------------------------
    // PASS 2: Deferred G-Buffer Geometry Pass
    // -------------------------------------------------------------------------
    glBindFramebuffer(GL_FRAMEBUFFER, gFbo);
    glViewport(0, 0, fbWidth, fbHeight);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    gbufferShader.use();
    gbufferShader.setMat4("uView", view);
    gbufferShader.setMat4("uProj", proj);
    gbufferShader.setFloat("uEmissiveScale", env.emissiveScale * cfg.indoorLightScale);
    drawScene(gbufferShader, true);

    timing.end(GpuTimer::Geometry);
    // -------------------------------------------------------------------------
    // PASS 2.5: Full-Resolution 32-Sample SSAO + Edge-Preserving Bilateral Blur
    // -------------------------------------------------------------------------
    glDisable(GL_DEPTH_TEST);
    if (cfg.enableSSAO || cfg.debugView == 7) {
        glBindFramebuffer(GL_FRAMEBUFFER, ssaoFbo);
        glViewport(0, 0, fbWidth, fbHeight);
        ssaoShader.use();
        ssaoShader.setMat4("uView", view);
        ssaoShader.setMat4("uProj", proj);
        ssaoShader.setVec2("uNoiseScale", glm::vec2((float)fbWidth / 4.0f, (float)fbHeight / 4.0f));
        ssaoShader.setFloat("uRadius", cfg.ssaoRadius);
        ssaoShader.setFloat("uBias", 0.025f);
        ssaoShader.setFloat("uPower", cfg.ssaoPower);

        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, gPosTex);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, gNormTex);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, ssaoNoiseTex);

        glBindVertexArray(quadVao);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // Bilateral blur pass
        glBindFramebuffer(GL_FRAMEBUFFER, ssaoBlurFbo);
        ssaoBlurShader.use();
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, ssaoColorTex);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, gNormTex);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, gPosTex);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
    }

    timing.end(GpuTimer::Occlusion);
    const float scatter = cfg.enableShafts && cfg.enableShadows && cfg.debugView == 0
        ? env.scattering * cfg.shaftStrength * cfg.sunIntensityScale : 0.f;
    if (scatter > 0.f) {
        glBindFramebuffer(GL_FRAMEBUFFER, shaftFbo);
        glViewport(0,0,fbWidth/2,fbHeight/2);
        shaftShader.use();
        shaftShader.setInt("uPosition",0);
        shaftShader.setInt("uShadow",1);
        shaftShader.setMat4("uLightVP",lightSpaceMatrix);
        shaftShader.setVec3("uEye",camPos);
        shaftShader.setVec3("uSun",sunDirN);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,gPosTex);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D,shadowDepthTex);
        glBindVertexArray(quadVao);
        glDrawArrays(GL_TRIANGLES,0,3);
        glBindVertexArray(0);
    }
    // -------------------------------------------------------------------------
    // PASS 3: Deferred Lighting Pass (Blinn-Phong / PBR + Shadow + SSAO + N Point Lights)
    // -------------------------------------------------------------------------
    glBindFramebuffer(GL_FRAMEBUFFER, hdrFbo);
    glViewport(0, 0, fbWidth, fbHeight);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    lightingShader.use();
    lightingShader.setInt("uShafts",7);
    lightingShader.setFloat("uScatter",scatter);
    glActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D,shaftTex);
    lightingShader.setVec3("uViewPos", camPos);
    lightingShader.setMat4("uLightSpaceMatrix", lightSpaceMatrix);
    lightingShader.setVec3("uDirLightDir", sunDirN);
    lightingShader.setVec3("uDirLightColor", env.sunColor);
    lightingShader.setFloat("uDirLightIntensity", env.sunIntensity * cfg.sunIntensityScale);
    lightingShader.setVec3("uSkyAmbient", env.skyAmbient);
    lightingShader.setVec3("uGroundAmbient", env.groundAmbient);
    lightingShader.setFloat("uSkyReflectBlend", env.skyReflectBlend);
    lightingShader.setFloat("uAmbientIntensity", env.ambientIntensity);
    lightingShader.setInt("uUsePBR", cfg.usePBR ? 1 : 0);
    lightingShader.setInt("uEnableShadows", cfg.enableShadows ? 1 : 0);
    lightingShader.setInt("uEnableSSAO", cfg.enableSSAO ? 1 : 0);
    lightingShader.setInt("uDebugView", cfg.debugView);
    lightingShader.setFloat("uBloomThreshold", cfg.bloomThreshold);

    int numLights = std::min((int)pointLights.size(), 24);
    lightingShader.setInt("uNumPointLights", numLights);
    for (int i = 0; i < numLights; ++i) {
        std::string idx = "[" + std::to_string(i) + "]";
        lightingShader.setVec3(("uPointLightPos" + idx).c_str(), pointLights[i].position);
        lightingShader.setVec3(("uPointLightColor" + idx).c_str(),
                               pointLights[i].color * (pointLights[i].intensity * cfg.indoorLightScale));
        lightingShader.setFloat(("uPointLightRadius" + idx).c_str(), pointLights[i].radius);
    }

    const int skyA = (env.skyboxPresetA >= 0) ? env.skyboxPresetA : skyboxPreset;
    const int skyB = (env.skyboxPresetB >= 0) ? env.skyboxPresetB : skyA;
    const int reflSky = (env.skyboxBlend > 0.5f) ? skyB : skyA;

    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, gPosTex);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, gNormTex);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, gAlbedoRoughTex);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, gEmissiveMetalTex);
    glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, shadowDepthTex);
    glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_CUBE_MAP, skybox.cubemapId(reflSky));
    glActiveTexture(GL_TEXTURE6); glBindTexture(GL_TEXTURE_2D, ssaoBlurTex);

    glBindVertexArray(quadVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);

    timing.end(GpuTimer::Lighting);
    // -------------------------------------------------------------------------
    // PASS 4: Copy G-Buffer Depth -> HDR FBO, then Forward Skybox + Steam + Sunbeams
    // -------------------------------------------------------------------------
    glBindFramebuffer(GL_READ_FRAMEBUFFER, gFbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, hdrFbo);
    glBlitFramebuffer(0, 0, fbWidth, fbHeight, 0, 0, fbWidth, fbHeight, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, hdrFbo);
    glEnable(GL_DEPTH_TEST);

    if (cfg.debugView == 0) {
        skybox.draw(view, proj, skyA, cfg.bloomThreshold, skyB, env.skyboxBlend);
        if (drawForward) drawForward({lightSpaceMatrix, skybox.cubemapId(skyA),
                                      skybox.cubemapId(skyB), shadowDepthTex});
    }

    timing.end(GpuTimer::Forward);
    // -------------------------------------------------------------------------
    // PASS 5: Ping-Pong Gaussian Blur for Bloom (10 passes on RTX 4060)
    // -------------------------------------------------------------------------
    glDisable(GL_DEPTH_TEST);
    int bw = std::max(fbWidth / 2, 32), bh = std::max(fbHeight / 2, 32);
    bool horizontal = true;
    GLuint srcTex = hdrBrightTex;
    if (cfg.enableBloom && cfg.debugView == 0) {
        blurShader.use();
        glViewport(0, 0, bw, bh);
        glBindVertexArray(quadVao);
        for (int pass = 0; pass < 10; ++pass) {
            glBindFramebuffer(GL_FRAMEBUFFER, pingpongFbo[horizontal ? 1 : 0]);
            blurShader.setInt("uHorizontal", horizontal ? 1 : 0);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, srcTex);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            srcTex = pingpongTex[horizontal ? 1 : 0];
            horizontal = !horizontal;
        }
        glBindVertexArray(0);
    }

    timing.end(GpuTimer::Bloom);
    // -------------------------------------------------------------------------
    // PASS 6A: HDR + Bloom + ACES Tone Mapping + Gamma -> LDR FBO (with Luma in A)
    // -------------------------------------------------------------------------
    glBindFramebuffer(GL_FRAMEBUFFER, ldrFbo);
    glViewport(0, 0, fbWidth, fbHeight);
    postShader.use();
    postShader.setInt("uEnableBloom", cfg.enableBloom ? 1 : 0);
    postShader.setFloat("uBloomStrength", cfg.bloomStrength);
    postShader.setFloat("uExposure", cfg.exposure);
    postShader.setInt("uIsDebugView", cfg.debugView != 0 ? 1 : 0);

    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, hdrColorTex);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, srcTex);

    glBindVertexArray(quadVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    timing.end(GpuTimer::ToneMap);
    // -------------------------------------------------------------------------
    // PASS 6B: NVIDIA FXAA Anti-Aliasing -> Default Framebuffer (Screen)
    // -------------------------------------------------------------------------
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, fbWidth, fbHeight);
    glClear(GL_COLOR_BUFFER_BIT);

    fxaaShader.use();
    fxaaShader.setInt("uEnableFXAA", (cfg.enableFXAA && cfg.debugView == 0) ? 1 : 0);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, ldrColorTex);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    timing.end(GpuTimer::FXAA);
}
