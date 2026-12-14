#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

// Closed Catmull-Rom spline with arc-length lookup table for constant-speed character patrol.
class SplinePath {
public:
    void build(const std::vector<glm::vec3>& controlPoints, int samples = 256) {
        pts = controlPoints;
        lutPos.clear();
        lutDist.clear();
        totalLen = 0.0f;
        if (pts.size() < 3) return;

        lutPos.reserve(samples + 1);
        lutDist.reserve(samples + 1);
        glm::vec3 prev = evalRaw(0.0f);
        lutPos.push_back(prev);
        lutDist.push_back(0.0f);
        for (int i = 1; i <= samples; ++i) {
            float u = (float)i / (float)samples * (float)pts.size();
            glm::vec3 p = evalRaw(u);
            totalLen += glm::length(p - prev);
            lutPos.push_back(p);
            lutDist.push_back(totalLen);
            prev = p;
        }
    }

    bool valid() const { return totalLen > 1e-4f && lutPos.size() >= 2; }
    float length() const { return totalLen; }

    glm::vec3 samplePosition(float dist) const {
        if (!valid()) return glm::vec3(0.0f);
        float d = std::fmod(dist, totalLen);
        if (d < 0.0f) d += totalLen;
        auto it = std::lower_bound(lutDist.begin(), lutDist.end(), d);
        size_t idx = (it == lutDist.begin()) ? 0 : (size_t)(it - lutDist.begin() - 1);
        if (idx + 1 >= lutDist.size()) return lutPos.back();
        float span = std::max(lutDist[idx + 1] - lutDist[idx], 1e-6f);
        float f = std::clamp((d - lutDist[idx]) / span, 0.0f, 1.0f);
        return glm::mix(lutPos[idx], lutPos[idx + 1], f);
    }

    void samplePose(float dist, glm::vec3& outPos, glm::vec3& outTangent) const {
        outPos = samplePosition(dist);
        glm::vec3 pBack = samplePosition(dist - 0.08f);
        glm::vec3 pFwd  = samplePosition(dist + 0.08f);
        glm::vec3 t = pFwd - pBack;
        t.y = 0.0f;
        outTangent = (glm::length(t) > 1e-5f) ? glm::normalize(t) : glm::vec3(0.0f, 0.0f, 1.0f);
    }

    float nearestDistance(const glm::vec3& target) const {
        if (!valid()) return 0.0f;
        float bestD2 = 1e30f;
        float bestDist = 0.0f;
        for (size_t i = 0; i + 1 < lutPos.size(); ++i) {
            glm::vec3 diff = lutPos[i] - target;
            float d2 = glm::dot(diff, diff);
            if (d2 < bestD2) {
                bestD2 = d2;
                bestDist = lutDist[i];
            }
        }
        return bestDist;
    }

private:
    std::vector<glm::vec3> pts;
    std::vector<glm::vec3> lutPos;
    std::vector<float> lutDist;
    float totalLen = 0.0f;

    glm::vec3 evalRaw(float u) const {
        const int n = (int)pts.size();
        int seg = ((int)std::floor(u)) % n;
        if (seg < 0) seg += n;
        float t = u - std::floor(u);
        const glm::vec3& p0 = pts[(seg - 1 + n) % n];
        const glm::vec3& p1 = pts[seg];
        const glm::vec3& p2 = pts[(seg + 1) % n];
        const glm::vec3& p3 = pts[(seg + 2) % n];
        float t2 = t * t;
        float t3 = t2 * t;
        return 0.5f * ((2.0f * p1) +
                       (-p0 + p2) * t +
                       (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                       (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
    }
};
