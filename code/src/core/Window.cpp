#include "core/Window.h"
#include "resource/Texture.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include <imm.h>
#include <algorithm>
#include <stdexcept>

Window::Window(int winW, int winH, bool headless, bool scaleToDesktop) {
    try {
        if (!glfwInit()) throw std::runtime_error("glfwInit failed");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        if (headless) {
            glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
            glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
            glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
        } else if (scaleToDesktop) {
            if (auto* monitor = glfwGetPrimaryMonitor()) {
                int w, h;
                float dpi;
                glfwGetMonitorWorkarea(monitor, nullptr, nullptr, &w, &h);
                glfwGetMonitorContentScale(monitor, &dpi, nullptr);
                const float scale = std::min({dpi, .95f * w / winW, .90f * h / winH});
                if (scale > 0) {
                    winW = int(winW * scale);
                    winH = int(winH * scale);
                }
            }
        }

        window = glfwCreateWindow(winW, winH, "Twilight Courtyard | Cozy Kitchen - OpenGL 3.3", nullptr, nullptr);
        if (!window) throw std::runtime_error("glfwCreateWindow failed");
        glfwMakeContextCurrent(window);
        glfwSwapInterval(headless ? 0 : 1);
        if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) throw std::runtime_error("GLAD init failed");
        if (!headless) setTextInput(false);
    } catch (...) {
        if (window) glfwDestroyWindow(window);
        glfwTerminate();
        throw;
    }
}

// Suppress composition only on the render window. Keep the user's original
// context for editable ImGui fields, without changing the system layout.
void Window::setTextInput(bool enabled) {
    if (textInput == enabled) return;
    HWND hwnd = glfwGetWin32Window(window);
    if (enabled) ImmAssociateContext(hwnd, static_cast<HIMC>(savedIme));
    else savedIme = ImmAssociateContext(hwnd, nullptr);
    textInput = enabled;
}

Window::~Window() {
    setTextInput(true);
    TextureLoader::releaseAll();
    glfwDestroyWindow(window);
    glfwTerminate();
}
