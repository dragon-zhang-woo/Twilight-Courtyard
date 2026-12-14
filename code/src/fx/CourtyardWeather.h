#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>

namespace module5 {
enum class Weather { Off, Fireflies, Snow };

struct WeatherKey {
    bool held = false;
    void update(Weather& mode, bool pressed, bool courtyardActive, bool uiCapturesKeyboard);
};

class CourtyardWeather {
public:
    // Supply a linked weather.vert + weather.frag program owned by the host.
    explicit CourtyardWeather(GLuint program);
    ~CourtyardWeather();
    CourtyardWeather(const CourtyardWeather&) = delete;
    CourtyardWeather& operator=(const CourtyardWeather&) = delete;

    glm::vec3 center{0.f,2.f,0.f};
    glm::vec3 halfSize{5.f,2.f,5.f};
    float particleRadius = .045f;
    void draw(const glm::mat4& view, const glm::mat4& projection, float seconds, Weather mode, float threshold) const;
private:
    GLuint program_, vao_=0;
    GLint view_, proj_, time_, snow_, center_, size_, radius_, threshold_;
};
} // namespace module5
