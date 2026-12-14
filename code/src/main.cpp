#include "core/Application.h"
#include <exception>
#include <iostream>

#ifdef _WIN32
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

int main(int argc, char** argv) try {
    return Application{}.run(argc, argv);
} catch (const std::exception& error) {
    std::cerr << "Application failed: " << error.what() << '\n';
    return 1;
}
