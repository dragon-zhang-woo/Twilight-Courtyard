#include "render/Skybox.h"
#include "resource/Texture.h"

#include <algorithm>
#include <array>

bool Skybox::init(const std::string& baseDir) {
    if (!shader.load("shaders/skybox.vert", "shaders/skybox.frag")) return false;

    static const float kCubeVerts[] = {
        -1,-1,-1,  -1, 1,-1,   1, 1,-1,   1, 1,-1,   1,-1,-1,  -1,-1,-1,
        -1,-1, 1,  -1,-1,-1,  -1, 1,-1,  -1, 1,-1,  -1, 1, 1,  -1,-1, 1,
         1,-1,-1,   1,-1, 1,   1, 1, 1,   1, 1, 1,   1, 1,-1,   1,-1,-1,
        -1,-1, 1,  -1, 1, 1,   1, 1, 1,   1, 1, 1,   1,-1, 1,  -1,-1, 1,
        -1, 1,-1,   1, 1,-1,   1, 1, 1,   1, 1, 1,  -1, 1, 1,  -1, 1,-1,
        -1,-1,-1,  -1,-1, 1,   1,-1,-1,   1,-1,-1,  -1,-1, 1,   1,-1, 1
    };

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kCubeVerts), kCubeVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glBindVertexArray(0);

    const char* names[3] = {"sunset", "morning", "night"};
    for (int i = 0; i < 3; ++i) {
        std::string dir = baseDir + "/" + names[i] + "/";
        std::array<std::string, 6> faces = {
            dir + "px.png", dir + "nx.png", dir + "py.png",
            dir + "ny.png", dir + "pz.png", dir + "nz.png"
        };
        cubemaps[i] = TextureLoader::loadCubemap(faces);
    }
    return true;
}

GLuint Skybox::cubemapId(int presetIndex) const {
    return cubemaps[std::clamp(presetIndex, 0, 2)];
}

void Skybox::draw(const glm::mat4& view, const glm::mat4& proj, int presetIndex, float bloomThreshold,
                  int presetB, float blend) const {
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    shader.use();
    shader.setMat4("uView", glm::mat4(glm::mat3(view)));
    shader.setMat4("uProj", proj);
    shader.setInt("uSkybox", 0);
    shader.setInt("uSkyboxB", 1);
    const bool useBlend = (presetB >= 0 && presetB != presetIndex && blend > 1e-4f);
    shader.setFloat("uBlend", useBlend ? std::clamp(blend, 0.0f, 1.0f) : 0.0f);
    shader.setFloat("uBloomThreshold", bloomThreshold);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapId(presetIndex));
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapId(useBlend ? presetB : presetIndex));
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
}

Skybox::~Skybox() {
    if (vao) glDeleteVertexArrays(1, &vao);
    if (vbo) glDeleteBuffers(1, &vbo);
}
