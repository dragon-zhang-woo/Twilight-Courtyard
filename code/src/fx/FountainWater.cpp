#include "fx/FountainWater.h"
#include <cmath>
#include <random>

bool FountainWater::init() {
    if (!shader.load("shaders/water.vert","shaders/water.frag")) return false;
    glGenVertexArrays(1,&vao);
    // Integer spatial frequencies give seamless, signed tangent-space slope maps.
    constexpr int size = 256;
    std::vector<glm::vec2> pixels(size*size,glm::vec2(0));
    std::mt19937 rng(31337);
    for (int k=0;k<24;++k) {
        glm::vec2 freq(float(int(rng()%27)-13), float(int(rng()%27)-13));
        if (glm::length(freq)<2) continue;
        glm::vec2 dir = glm::normalize(freq);
        float phase = float(rng()%1000)*.006283185f;
        for (int y=0; y<size; ++y) for (int x=0; x<size; ++x) {
            float angle = glm::dot(freq,glm::vec2(x,y))*(6.283185f/size)+phase;
            pixels[y*size+x] += dir*(.18f*std::cos(angle));
        }
    }
    glGenTextures(1,&slopes);
    glBindTexture(GL_TEXTURE_2D,slopes);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RG16F,size,size,0,GL_RG,GL_FLOAT,pixels.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
    return true;
}

void FountainWater::draw(const glm::mat4& vp, const glm::vec3& eye, const EnvironmentLighting& env,
                         const RenderSettings& cfg, const ForwardLight& light, float time, float lamps) const {
    if (!cfg.enableWater || eye.y <= .572f) return;
    shader.use();
    shader.setMat4("uVP",vp);
    shader.setMat4("uLightVP",light.lightVP);
    shader.setVec3("uEye",eye);
    shader.setVec3("uSun",glm::normalize(env.sunDir));
    shader.setVec3("uRadiance",env.sunColor*env.sunIntensity*cfg.sunIntensityScale);
    shader.setFloat("uBlend",env.skyboxBlend);
    shader.setFloat("uTime",time);
    shader.setFloat("uLampScale",lamps*cfg.indoorLightScale);
    shader.setFloat("uThreshold",cfg.bloomThreshold);
    shader.setFloat("uStrength",cfg.rippleStrength);
    shader.setInt("uShadows",cfg.enableShadows);
    shader.setInt("uWaves",0);
    shader.setInt("uSkyA",1);
    shader.setInt("uSkyB",2);
    shader.setInt("uShadow",3);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,slopes);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_CUBE_MAP,light.skyA);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_CUBE_MAP,light.skyB);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D,light.shadow);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLE_STRIP,0,4);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glActiveTexture(GL_TEXTURE0);
}

FountainWater::~FountainWater() {
    if (vao) glDeleteVertexArrays(1, &vao);
    if (slopes) glDeleteTextures(1, &slopes);
}
