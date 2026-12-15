#pragma once
struct GLFWwindow;

class Window {
public:
    Window(int width, int height, bool headless, bool scaleToDesktop);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    GLFWwindow* handle() const { return window; }
    void setTextInput(bool enabled);
private:
    void* savedIme = nullptr;
    bool textInput = true;
    GLFWwindow* window = nullptr;
};
