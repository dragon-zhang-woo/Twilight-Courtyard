#pragma once
struct GLFWwindow;

class Window {
public:
    Window(int width, int height, bool headless);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    GLFWwindow* handle() const { return window; }
private:
    GLFWwindow* window = nullptr;
};
