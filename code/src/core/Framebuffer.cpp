#include "core/Framebuffer.h"
#include <stdexcept>

void Framebuffer::reset() {
    if (handle) glDeleteFramebuffers(1, &handle);
    if (depth) glDeleteRenderbuffers(1, &depth);
    if (!textures.empty()) glDeleteTextures(static_cast<GLsizei>(textures.size()), textures.data());
    handle = depth = 0;
    textures.clear();
    colors.clear();
}

void Framebuffer::begin(int w, int h) {
    reset();
    width = w;
    height = h;
    glGenFramebuffers(1, &handle);
    glBindFramebuffer(GL_FRAMEBUFFER, handle);
}

GLuint Framebuffer::texture(GLenum attachment, GLenum internalFormat, GLenum format,
                            GLenum type, GLenum filter) {
    textures.push_back(0);
    GLuint& name = textures.back();
    glGenTextures(1, &name);
    glBindTexture(GL_TEXTURE_2D, name);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, GL_TEXTURE_2D, name, 0);
    if (attachment >= GL_COLOR_ATTACHMENT0 && attachment <= GL_COLOR_ATTACHMENT15)
        colors.push_back(attachment);
    return name;
}

void Framebuffer::depthStencil() {
    glGenRenderbuffers(1, &depth);
    glBindRenderbuffer(GL_RENDERBUFFER, depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depth);
}

void Framebuffer::finish() const {
    if (colors.empty()) {
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
    } else glDrawBuffers(static_cast<GLsizei>(colors.size()), colors.data());
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("Incomplete OpenGL framebuffer");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
