#pragma once
#include "scene/CourtyardTour.h"
#include <functional>
#include <memory>
#include <string>

struct GLFWwindow;
class DebugUI {
public:
    explicit DebugUI(GLFWwindow* window);
    ~DebugUI();
    DebugUI(const DebugUI&) = delete;
    DebugUI& operator=(const DebugUI&) = delete;
    void beginFrame();
    float subjectOffset() const { return offset; }
    void draw(const std::string& gpuName, Renderer& renderer, RenderSettings& cfg,
              const std::vector<std::unique_ptr<IScene>>& scenes, int& activeScene,
              IScene*& current, const std::function<bool(int)>& activate,
              Camera& camera, CourtyardTour& tour, double now);
private:
    GLFWwindow* window;
    float scale = 0;
    float offset = 0;
    bool resetLayout = true;
};
