#include "resource/Texture.h"
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <iostream>
#include <unordered_map>

namespace TextureLoader {

namespace {
std::vector<GLuint> owned;
GLuint defaults[4]{};
std::unordered_map<std::string, GLuint> gCache;

GLuint uploadPixels(const unsigned char* pixels, int w, int h, int channels, bool srgb) {
    GLenum srcFmt = GL_RGBA;
    GLenum dstFmt = srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8;
    if (channels == 1) {
        srcFmt = GL_RED;
        dstFmt = GL_R8;
    } else if (channels == 3) {
        srcFmt = GL_RGB;
        dstFmt = srgb ? GL_SRGB8 : GL_RGB8;
    } else if (channels == 4) {
        srcFmt = GL_RGBA;
        dstFmt = srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8;
    }

    GLuint tex = 0;
    glGenTextures(1, &tex);
    owned.push_back(tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, dstFmt, w, h, 0, srcFmt, GL_UNSIGNED_BYTE, pixels);
    glGenerateMipmap(GL_TEXTURE_2D);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    // 16x Anisotropic Filtering for crisp oblique wood floor, tile & marble textures on RTX 4060
    constexpr GLenum kMaxAniso = 0x84FE;
    constexpr GLenum kMaxAnisoLimit = 0x84FF;
    GLfloat maxAniso = 1.0f;
    glGetFloatv(kMaxAnisoLimit, &maxAniso);
    if (maxAniso > 1.0f) {
        glTexParameterf(GL_TEXTURE_2D, kMaxAniso, maxAniso > 16.0f ? 16.0f : maxAniso);
    }
    return tex;
}
}  // namespace

GLuint load2D(const std::string& path, bool srgb) {
    const std::string key = path + (srgb ? "|srgb" : "|lin");
    if (auto it = gCache.find(key); it != gCache.end()) return it->second;

    stbi_set_flip_vertically_on_load(false);
    int w = 0, h = 0, c = 0;
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &c, 0);
    if (!data) {
        std::cerr << "[Texture] failed to load: " << path << " (" << stbi_failure_reason() << ")\n";
        return 0;
    }
    GLuint id = uploadPixels(data, w, h, c, srgb);
    stbi_image_free(data);
    gCache[key] = id;
    return id;
}

GLuint loadFromMemory(const unsigned char* bytes, int byteSize, const std::string& cacheKey, bool srgb) {
    const std::string key = cacheKey + (srgb ? "|srgb" : "|lin");
    if (auto it = gCache.find(key); it != gCache.end()) return it->second;

    stbi_set_flip_vertically_on_load(false);
    int w = 0, h = 0, c = 0;
    unsigned char* data = stbi_load_from_memory(bytes, byteSize, &w, &h, &c, 0);
    if (!data) {
        std::cerr << "[Texture] failed to decode memory texture: " << cacheKey << "\n";
        return 0;
    }
    GLuint id = uploadPixels(data, w, h, c, srgb);
    stbi_image_free(data);
    gCache[key] = id;
    return id;
}

GLuint loadFromRGBA(const unsigned char* rgba, int width, int height, bool srgb) {
    return uploadPixels(rgba, width, height, 4, srgb);
}

GLuint createSolid(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
    unsigned char px[4] = {r, g, b, a};
    GLuint tex = 0;
    glGenTextures(1, &tex);
    owned.push_back(tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    return tex;
}

GLuint loadCubemap(const std::array<std::string, 6>& faces) {
    stbi_set_flip_vertically_on_load(false);
    GLuint tex = 0;
    glGenTextures(1, &tex);
    owned.push_back(tex);
    glBindTexture(GL_TEXTURE_CUBE_MAP, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    for (int i = 0; i < 6; ++i) {
        int w = 0, h = 0, c = 0;
        unsigned char* data = stbi_load(faces[i].c_str(), &w, &h, &c, 3);
        if (!data) {
            std::cerr << "[Cubemap] failed to load face: " << faces[i] << "\n";
            continue;
        }
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_SRGB8, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
        stbi_image_free(data);
    }
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    return tex;
}

GLuint defaultWhite() {
    GLuint& id = defaults[0];
    if (!id) id = createSolid(255, 255, 255, 255);
    return id;
}

GLuint defaultBlack() {
    GLuint& id = defaults[1];
    if (!id) id = createSolid(0, 0, 0, 255);
    return id;
}

GLuint defaultNormal() {
    GLuint& id = defaults[2];
    if (!id) id = createSolid(128, 128, 255, 255);
    return id;
}

GLuint defaultORM() {
    // R=AO(1.0), G=Roughness(1.0 -> scaled by factor), B=Metallic(1.0 -> scaled by factor)
    GLuint& id = defaults[3];
    if (!id) id = createSolid(255, 255, 255, 255);
    return id;
}

void releaseAll() {
    if (!owned.empty()) glDeleteTextures(static_cast<GLsizei>(owned.size()), owned.data());
    owned.clear();
    gCache.clear();
    for (auto& id : defaults) id = 0;
}
}  // namespace TextureLoader
