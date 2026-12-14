#pragma once
#include "core/FreeFlyBounds.h"

// World coordinates from export_courtyard.py and generate_kitchen_assets.py.
// The camera radius is applied only by FreeFlyBounds, never baked into a solid.
namespace SceneBounds {
inline module5::FreeFlyBounds courtyard() {
    module5::FreeFlyBounds b{{{-8.84f,.045f,-18.34f},{8.84f,5.32f,11.72f}}, {}, .2f};
    auto box = [&](float x, float z, float dx, float dz, float bottom, float top) {
        b.solids.push_back({{x-dx,bottom,z-dz},{x+dx,top,z+dz}});
    };
    auto column = [&](float x, float z) {
        box(x,z,.45f,.45f,0,.67f);
        box(x,z,.27f,.27f,.67f,3.05f);
        box(x,z,.44f,.44f,3.05f,3.6f);
    };
    for (float side : {-1.f,1.f}) {
        const float x = side * 6.f;
        for (int i=-3; i<=3; ++i) column(x,i*3.6f);
        // Arcade lintels and entrance jambs leave the passageways open.
        box(x,0,.33f,11.6f,3.6f,6);
        for (float z : {-11.44f,11.44f}) box(x,z,.25f,.58f,0,6);
        box(side*5.1f,-12,3.68f,.61f,0,6);
        box(side*6.4f,-15.3f,2.5f,3.4f,0,6);
        column(side*3.1f,-15.6f);
        for (float u : {3.35f,6.85f}) box(side*u,10.35f,1.35f,.395f,0,.66f);
    }
    box(0,-12,1.5f,.52f,2.70f,6);
    for (int i=0; i<6; ++i) column(i*3.6f-9.f,11.53f);
    box(0,11.55f,9,.24f,3.6f,6);
    box(0,10.7f,2.2f,1.25f,0,.45f);
    // Stepped plinth, basin, two bowls and finial, centred at (0,0,2).
    box(0,2,1.78f,1.78f,0,.24f);
    box(0,2,1.6f,1.6f,.24f,.69f);
    box(0,2,.91f,.91f,.69f,1.45f);
    box(0,2,.54f,.54f,1.45f,2.21f);
    box(0,2,.18f,.18f,2.21f,2.58f);
    return b;
}

inline module5::FreeFlyBounds kitchen() {
    // The open edges of the diorama are virtual walls in Free-Fly.
    return {{{-3.2f,0,-2.8f},{3.2f,2.98f,2.8f}}, {
        {{-.78f,0,.22f},{1.28f,.86f,1.38f}},      // island
        {{-3.2f,0,-2.8f},{2.34f,.93f,-1.93f}},   // rear counter
        {{-3.2f,0,-2.f},{-2.35f,.93f,1.66f}},     // sink
        {{2.34f,0,-2.8f},{3.2f,2.08f,-1.88f}},   // fridge
        {{-2.30f,1.72f,-2.8f},{-.58f,2.66f,-2.29f}},
        {{-.91f,0,1.41f},{.15f,.8f,2.23f}},      // chairs
        {{.23f,0,1.41f},{1.29f,.8f,2.23f}}
    }, .2f};
}
inline const glm::vec3 courtyardSpawn{0,1.65f,-6};
inline const glm::vec3 kitchenSpawn{2,1.55f,1.6f};
}
