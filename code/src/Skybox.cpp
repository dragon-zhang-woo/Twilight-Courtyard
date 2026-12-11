#include "Skybox.h"
#include "Texture.h"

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

    const char* names[4] = {"sunset", "morning", "night", "space"};
    for (int i = 0; i < 4; ++i) {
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
    return cubemaps[std::clamp(presetIndex, 0, 3)];
}

void Skybox::draw(const glm::mat4& view, const glm::mat4& proj, int presetIndex, float bloomThreshold) const {
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    shader.use();
    shader.setMat4("uView", glm::mat4(glm::mat3(view)));
    shader.setMat4("uProj", proj);
    shader.setInt("uSkybox", 0);
    shader.setFloat("uBloomThreshold", bloomThreshold);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapId(presetIndex));
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
}
