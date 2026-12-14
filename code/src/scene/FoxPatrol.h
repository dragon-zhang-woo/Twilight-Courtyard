#pragma once
#include "core/SplinePath.h"
#include "scene/Model.h"

// Route distances are in metres. The wait clock is real time, independent of gait.
class FoxPatrol {
public:
    bool build(const std::vector<Model::Marker>& path, const std::vector<Model::Marker>& stops) {
        std::vector<glm::vec3> points;
        for (const auto& marker : path) {
            glm::vec3 p(marker.second[3]);
            // Pass behind camera 5 instead of crossing its line of sight to the seated fox.
            if (marker.first == "PATH_fox_07") p += glm::vec3(-.68f, 0, -1.65f);
            if (marker.first == "PATH_fox_08") p += glm::vec3(-1.52f, 0, -.72f);
            points.push_back(p);
        }
        curve.build(points, int(points.size()) * 64);
        if (!curve.valid()) return false;
        stopDistances.clear();
        for (const auto& marker : stops)
            stopDistances.push_back(curve.nearestDistance(glm::vec3(marker.second[3])));
        if (stopDistances.empty()) return false;
        std::sort(stopDistances.begin(), stopDistances.end());
        // Start on the near side, heading towards the entrance.
        distance = curve.nearestDistance(glm::vec3(1.8f, 0.f, -.45f));
        wait = 0.f;
        next = std::upper_bound(stopDistances.begin(), stopDistances.end(), distance) - stopDistances.begin();
        next %= stopDistances.size();
        return true;
    }

    void advance(float dt, float speed) {
        if (wait > 0.f) {
            wait = (wait <= dt + 1e-5f) ? 0.f : wait - dt;
            return;
        }
        float gap = stopDistances[next] - distance;
        if (gap < 0.f) gap += curve.length();
        const float step = .78f * dt * speed;
        if (step >= gap) {
            distance = stopDistances[next];
            next = (next + 1) % stopDistances.size();
            wait = 2.5f;
        } else distance = std::fmod(distance + step, curve.length());
    }

    bool stopped() const { return wait > 0.f; }
    void pose(glm::vec3& position, glm::vec3& tangent) const {
        curve.samplePose(distance, position, tangent);
    }

private:
    SplinePath curve;
    std::vector<float> stopDistances;
    size_t next = 0;
    float distance = 0.f, wait = 0.f;
};
