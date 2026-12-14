#pragma once
#include "scene/Model.h"

// Per actor. Automatic mode owns movement and clip selection, never the UI clock.
struct AnimationControls {
    Animator animator;
    bool automatic = true;
    float fade = 0.30f;

    bool driving() const { return automatic && !animator.paused; }
    void draw(const char* behavior);
};
