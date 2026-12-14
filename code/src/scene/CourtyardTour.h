#pragma once
#include "core/Camera.h"
#include "scene/IScene.h"
#include <vector>

// Positions and focus points share time knots, with independent cubic tangents.
// The extra knots route the camera through open bays rather than through pillars.
class CourtyardTour {
    struct Key { float t; glm::vec3 eye, aim; };
    std::vector<Key> keys;
public:
    static constexpr float duration = 60.f;
    bool playing = false;
    double started = 0;

    void start(const Views& views, double now) {
        keys.clear();
        auto preset = [&](float time, int n) {
            Camera cam;
            const auto& p = views[n];
            cam.setPreset(p.target,p.dist,p.yaw,p.pitch);
            keys.push_back({time,cam.position(),p.target});
        };
        preset(0,0);
        keys.push_back({4,{0,2.1f,-10.5f},{0,1.8f,2}});
        keys.push_back({8,{-2.35f,1.85f,-6.4f},{0,1.55f,2}});
        preset(13,1);
        keys.push_back({16,{-2.35f,1.45f,-2.85f},{0,1.1f,2}});
        keys.push_back({21,{2.1f,2.2f,-6.25f},{1.1f,1.8f,2}});
        keys.push_back({24.5f,{5.75f,1.88f,-9.05f},{6.85f,2.65f,-3.7f}});
        preset(27,2);
        keys.push_back({32,{7.55f,1.6f,-2.6f},{7.0f,1.9f,7.5f}});
        keys.push_back({36,{7.43f,1.85f,3.65f},{4.25f,1.75f,7.5f}});
        keys.push_back({38,{6.f,2.05f,5.42f},{.45f,1.45f,4.5f}});
        keys.push_back({42,{1.2f,2.75f,7.9f},{0,1.5f,1.4f}});
        preset(47,3);
        keys.push_back({51,{-4.4f,1.75f,4.55f},{0,1.1f,1.85f}});
        keys.push_back({55,{-3.55f,1.1f,.54f},{-1.46f,.45f,.44f}});
        preset(59,4);
        preset(duration,4);
        playing = true;
        started = now;
    }

    void sample(Camera& camera, float seconds) const {
        float t = std::clamp(seconds, 0.f, duration);
        size_t i = 0;
        while (i+2 < keys.size() && keys[i+1].t < t) ++i;
        const Key& a = keys[i ? i-1 : i];
        const Key& b = keys[i];
        const Key& c = keys[i+1];
        const Key& d = keys[std::min(i+2,keys.size()-1)];
        float dt = c.t-b.t, u = (t-b.t)/dt;
        auto cubic = [&](glm::vec3 Key::* field) {
            auto m0 = (c.*field-a.*field)*(dt/(c.t-a.t));
            auto m1 = (d.*field-b.*field)*(dt/(d.t-b.t));
            if (!i || b.t >= 59.f) m0 = glm::vec3(0);
            if (c.t >= 59.f) m1 = glm::vec3(0);
            return glm::mix(b.*field,c.*field,u*u*(3.f-2.f*u))
                 + (u*(1-u))*((1-u)*m0-u*m1);
        };
        const auto aim = cubic(&Key::aim);
        const auto offset = cubic(&Key::eye) - aim;
        const float dist = glm::length(offset);
        camera.setPreset(aim,dist,glm::degrees(std::atan2(offset.z,offset.x)),
                         glm::degrees(std::asin(std::clamp(offset.y/dist,-1.f,1.f))));
    }
};
