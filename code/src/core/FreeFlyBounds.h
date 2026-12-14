#pragma once
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

namespace module5 {
struct Box { glm::vec3 min, max; };

// Camera center moves inside room and outside solids, with radius clearance.
// Set the boxes in world space. Enter Free-Fly at a valid spawn.
struct FreeFlyBounds {
    Box room;
    std::vector<Box> solids;
    float radius = .2f;

    bool canStand(glm::vec3 p) const {
        const glm::vec3 lo = room.min + radius, hi = room.max - radius;
        if (!glm::all(glm::greaterThanEqual(p, lo)) ||
            !glm::all(glm::lessThanEqual(p, hi))) return false;
        for (const Box& box : solids) {
            if (glm::all(glm::greaterThan(p, box.min-radius)) &&
                glm::all(glm::lessThan(p, box.max+radius))) return false;
        }
        return true;
    }

    glm::vec3 move(glm::vec3 p, glm::vec3 delta) const {
        // Sweep the segment against every expanded solid. Block the earliest
        // hit axis, then sweep the remaining tangential motion (wall sliding).
        const auto lo = room.min + radius, hi = room.max - radius;
        if (!canStand(p)) return p;
        for (int pass=0; pass<3; ++pass) {
            float first = 1.f;
            int axis = -1;
            float contact = 0.f;
            for (int k=0; k<3; ++k) {
                if (delta[k] == 0.f) continue;
                const float wall = delta[k]>0.f ? hi[k] : lo[k];
                const float t = (wall-p[k])/delta[k];
                if (t<first) { first=t; axis=k; contact=wall; }
            }
            for (const Box& box : solids) {
                float enter=-1.f, leave=first;
                int face=-1;
                for (int k=0; k<3; ++k) {
                    const float a=box.min[k]-radius, b=box.max[k]+radius;
                    if (delta[k]==0.f) {
                        if (p[k]<=a || p[k]>=b) { leave=-2.f; break; }
                        continue;
                    }
                    float nearTime=(a-p[k])/delta[k], farTime=(b-p[k])/delta[k];
                    if (nearTime>farTime) std::swap(nearTime,farTime);
                    if (nearTime>enter) { enter=nearTime; face=k; }
                    leave=std::min(leave,farTime);
                }
                if (face>=0 && enter>=0.f && enter<leave && enter<first) {
                    first=enter; axis=face;
                    contact=delta[axis]>0.f ? box.min[axis]-radius : box.max[axis]+radius;
                }
            }
            p+=first*delta;
            if (axis<0) break;
            p[axis]=contact;
            delta*=1.f-first;
            delta[axis]=0.f;
        }
        return glm::clamp(p,lo,hi);
    }
};
} // namespace module5
