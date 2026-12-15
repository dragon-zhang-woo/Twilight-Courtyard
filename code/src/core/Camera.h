#pragma once
#include "core/FreeFlyBounds.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

// Dual-mode camera:
//  - Orbit mode: left-drag orbits around target, right-drag pans, wheel zooms.
//  - Free-fly mode: left-drag looks around, WASD/QE moves smoothly inside the kitchen.
class Camera {
public:
    enum class Mode { Orbit = 0, FreeFly = 1 };

    Mode mode = Mode::Orbit;
    int trackedPreset = -1;

    // Orbit parameters
    glm::vec3 target{0.0f, 1.05f, -0.35f};
    float distance = 6.2f;
    float orbitYaw = 38.0f;    // degrees around +Y (0 = +X, 90 = +Z)
    float orbitPitch = 24.0f;  // degrees above horizon

    // Free-fly parameters
    glm::vec3 flyPos{3.8f, 2.2f, 3.8f};
    float flyYaw = -135.0f;
    float flyPitch = -16.0f;
    float flySpeed = 2.8f;

    float fov = 45.0f;

    void setPreset(const glm::vec3& tgt, float dist, float yawDeg, float pitchDeg, int follow = -1) {
        trackedPreset = follow;
        mode = Mode::Orbit;
        target = tgt;
        distance = dist;
        orbitYaw = yawDeg;
        orbitPitch = pitchDeg;
        syncFlyFromOrbit();
    }

    void validateFly(const module5::FreeFlyBounds* bounds, glm::vec3 spawn) {
        if (bounds && !bounds->canStand(flyPos)) flyPos = spawn;
    }

    void toggleMode() {
        trackedPreset = -1;
        if (mode == Mode::Orbit) {
            syncFlyFromOrbit();
            mode = Mode::FreeFly;
        } else {
            // Re-anchor orbit target 3.5m in front of fly position
            glm::vec3 f = flyForward();
            target = flyPos + f * 3.5f;
            distance = 3.5f;
            glm::vec3 offset = flyPos - target;
            orbitPitch = glm::degrees(std::asin(std::clamp(offset.y / distance, -0.99f, 0.99f)));
            orbitYaw = glm::degrees(std::atan2(offset.z, offset.x));
            mode = Mode::Orbit;
        }
    }

    void rotate(float dx, float dy) {
        if (dx != 0 || dy != 0) trackedPreset = -1;
        if (mode == Mode::Orbit) {
            orbitYaw += dx * 0.28f;
            orbitPitch = std::clamp(orbitPitch + dy * 0.28f, -20.0f, 82.0f);
        } else {
            flyYaw += dx * 0.22f;
            flyPitch = std::clamp(flyPitch - dy * 0.22f, -85.0f, 85.0f);
        }
    }

    void pan(float dx, float dy) {
        if (dx != 0 || dy != 0) trackedPreset = -1;
        if (mode != Mode::Orbit) return;
        glm::vec3 f = glm::normalize(target - position());
        glm::vec3 r = glm::normalize(glm::cross(f, glm::vec3(0, 1, 0)));
        glm::vec3 u = glm::normalize(glm::cross(r, f));
        float scale = distance * 0.0016f;
        target += (-r * dx + u * dy) * scale;
    }

    void zoom(float scroll, const module5::FreeFlyBounds* bounds = nullptr) {
        if (scroll != 0) trackedPreset = -1;
        if (mode == Mode::Orbit) {
            distance = std::clamp(distance * (1.0f - scroll * 0.1f), 1.0f, 18.0f);
        } else {
            const glm::vec3 delta = flyForward() * (scroll * 0.35f);
            flyPos = bounds ? bounds->move(flyPos, delta) : flyPos + delta;
        }
    }

    void moveFree(float forward, float right, float up, float dt, const module5::FreeFlyBounds* bounds = nullptr) {
        if (forward || right || up) trackedPreset = -1;
        if (mode == Mode::Orbit) {
            // Even in orbit mode, allow WASD to gently pan the target horizontally
            glm::vec3 f = target - position();
            f.y = 0.0f;
            if (glm::length(f) > 1e-4f) f = glm::normalize(f);
            glm::vec3 r = glm::normalize(glm::cross(f, glm::vec3(0, 1, 0)));
            target += (f * forward + r * right + glm::vec3(0, up, 0)) * (flySpeed * dt);
        } else {
            glm::vec3 f = flyForward();
            glm::vec3 r = glm::normalize(glm::cross(f, glm::vec3(0, 1, 0)));
            const glm::vec3 delta = (f * forward + r * right + glm::vec3(0, up, 0)) * (flySpeed * dt);
            flyPos = bounds ? bounds->move(flyPos, delta) : flyPos + delta;
        }
    }

    glm::vec3 position() const {
        if (mode == Mode::FreeFly) return flyPos;
        float y = glm::radians(orbitYaw), p = glm::radians(orbitPitch);
        return target + distance * glm::vec3(std::cos(p) * std::cos(y), std::sin(p), std::cos(p) * std::sin(y));
    }

    glm::vec3 flyForward() const {
        float y = glm::radians(flyYaw), p = glm::radians(flyPitch);
        return glm::normalize(glm::vec3(std::cos(p) * std::cos(y), std::sin(p), std::cos(p) * std::sin(y)));
    }

    glm::mat4 view() const {
        if (mode == Mode::Orbit) {
            return glm::lookAt(position(), target, glm::vec3(0, 1, 0));
        }
        return glm::lookAt(flyPos, flyPos + flyForward(), glm::vec3(0, 1, 0));
    }

    glm::mat4 projection(float aspect) const {
        return glm::perspective(glm::radians(fov), std::max(aspect, 0.1f), 0.08f, 120.0f);
    }

private:
    void syncFlyFromOrbit() {
        flyPos = position();
        glm::vec3 dir = glm::normalize(target - flyPos);
        flyPitch = glm::degrees(std::asin(std::clamp(dir.y, -0.99f, 0.99f)));
        flyYaw = glm::degrees(std::atan2(dir.z, dir.x));
    }
};
