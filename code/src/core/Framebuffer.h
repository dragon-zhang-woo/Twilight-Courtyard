#pragma once
#include <glad/glad.h>
#include <vector>

// Owns every attachment created through this target. Rebuild on resize.
class Framebuffer {
public:
    Framebuffer() = default;
    Framebuffer(const Framebuffer&) = delete;
    Framebuffer& operator=(const Framebuffer&) = delete;
    ~Framebuffer() { reset(); }
    GLuint id() const { return handle; }
    void begin(int w, int h);
    GLuint texture(GLenum attachment, GLenum internalFormat, GLenum format,
                   GLenum type = GL_FLOAT, GLenum filter = GL_NEAREST);
    void depthStencil();
    void finish() const;
private:
    void reset();
    GLuint handle = 0, depth = 0;
    int width = 0, height = 0;
    std::vector<GLuint> textures;
    std::vector<GLenum> colors;
};
