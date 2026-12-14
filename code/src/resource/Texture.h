#pragma once
#include <glad/glad.h>
#include <string>
#include <array>

struct Texture2D {
    GLuint id = 0;
    int width = 0;
    int height = 0;
};

namespace TextureLoader {
void releaseAll();

// Load 2D texture from disk (caches by path + srgb flag).
GLuint load2D(const std::string& path, bool srgb = true);

// Load 2D texture from compressed bytes in memory (e.g. embedded GLB textures).
GLuint loadFromMemory(const unsigned char* data, int byteSize, const std::string& cacheKey, bool srgb = true);

// Load raw RGBA8 pixel buffer (e.g. uncompressed Assimp embedded texture).
GLuint loadFromRGBA(const unsigned char* rgba, int width, int height, bool srgb = true);

// Create a 1x1 solid fallback texture (e.g. default white, flat normal, default ORM).
GLuint createSolid(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255);

// Load a 6-face cubemap: {px, nx, py, ny, pz, nz}.
GLuint loadCubemap(const std::array<std::string, 6>& faces);

// Global fallback textures (created lazily after OpenGL context init).
GLuint defaultWhite();
GLuint defaultBlack();
GLuint defaultNormal();
GLuint defaultORM();

}  // namespace TextureLoader
