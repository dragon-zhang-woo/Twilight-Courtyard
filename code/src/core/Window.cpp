#include "core/Window.h"
#include "resource/Texture.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <stdexcept>

Window::Window(int winW, int winH, bool headless) {
    try {
        if (!glfwInit()) throw std::runtime_error("glfwInit failed");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        if (headless) {
            glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
            glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
            glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
        }

        window = glfwCreateWindow(winW, winH, "Twilight Courtyard | Cozy Kitchen - OpenGL 3.3", nullptr, nullptr);
        if (!window) throw std::runtime_error("glfwCreateWindow failed");
        glfwMakeContextCurrent(window);
        glfwSwapInterval(headless ? 0 : 1);
        if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) throw std::runtime_error("GLAD init failed");
    } catch (...) {
        if (window) glfwDestroyWindow(window);
        glfwTerminate();
        throw;
    }
}

Window::~Window() {
    TextureLoader::releaseAll();
    glfwDestroyWindow(window);
    glfwTerminate();
}
