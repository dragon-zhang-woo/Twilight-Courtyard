#pragma once
#include "core/Camera.h"

class Application {
public:
    int run(int argc, char** argv);
private:
    Camera camera;
};
