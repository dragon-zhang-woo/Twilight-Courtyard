// Run from the code directory.
#include "core/FreeFlyBounds.h"
#include "fx/CourtyardWeather.h"
#include "scene/SceneBounds.h"
#include "core/Camera.h"
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <iostream>
#include <vector>

using namespace module5;
void check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
GLuint compile(GLenum type,const char* path) {
    std::ifstream file(path);
    check(bool(file),"missing shader");
    std::ostringstream stream;
    stream<<file.rdbuf();
    auto source=stream.str();
    const char* ptr=source.c_str();
    GLuint shader=glCreateShader(type);
    glShaderSource(shader,1,&ptr,nullptr);
    glCompileShader(shader);
    GLint ok;
    glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    char log[2048]{};
    glGetShaderInfoLog(shader,sizeof(log),nullptr,log);
    check(ok,log);
    return shader;
}

GLuint linkProgram(const char* vertex,const char* fragment) {
    GLuint program=glCreateProgram();
    for(auto shader:{compile(GL_VERTEX_SHADER,vertex),
                     compile(GL_FRAGMENT_SHADER,fragment)}) {
        glAttachShader(program,shader); glDeleteShader(shader);
    }
    glLinkProgram(program);
    GLint ok;
    glGetProgramiv(program,GL_LINK_STATUS,&ok);
    check(ok,"link");
    return program;
}

int main() {
    FreeFlyBounds space{{{-5,-2,-5},{5,4,5}}, {{{0,-2,-1},{.05f,4,1}}}, .2f};
    auto p=space.move({-3,0,0},{12,0,1});
    check(std::abs(p.x+.2f)<1e-5f && std::abs(p.z-1)<1e-5f,"thin wall / slide");
    check(space.move(p,{1,0,0}).x==p.x,"standing against wall");
    check(space.move(p,{-1,0,0}).x<p.x,"move away");
    check(space.move({-3,0,0},{0,99,0}).y==3.8f,"ceiling");
    check(!space.canStand({0,0,0}),"invalid spawn");
    const auto court = SceneBounds::courtyard();
    const auto kitchen = SceneBounds::kitchen();
    check(court.canStand(SceneBounds::courtyardSpawn), "courtyard spawn");
    check(kitchen.canStand(SceneBounds::kitchenSpawn), "kitchen spawn");
    check(!court.canStand({6,1.6f,0}) && court.canStand({7.55f,1.58f,-9.3f}), "arcade");
    check(court.move({0,1.6f,-14.5f},{0,0,8}).z > -7, "entrance passage");
    check(court.move({0,1.3f,-4},{0,0,10}).z < 1, "fountain");
    check(court.move({5,1.6f,1.8f},{3,0,0}).x > 7.9f, "open bay");
    check(!kitchen.canStand({.25f,.6f,.85f}), "island");
    check(kitchen.move({2,1.6f,0},{0,0,20}).z <= 2.6f, "kitchen perimeter");
    Camera follow;
    follow.setPreset({0, .27f, 0}, 1.85f, 78.f, 49.f, 4);
    follow.rotate(0, 0);
    check(follow.trackedPreset == 4, "click without dragging preserves tracking");
    auto releases = [&](auto input) {
        Camera c = follow;
        input(c);
        check(c.trackedPreset == -1, "manual camera must release tracking");
    };
    releases([](Camera& c){ c.rotate(1, 0); });
    releases([](Camera& c){ c.pan(0, 1); });
    releases([](Camera& c){ c.zoom(1); });
    releases([](Camera& c){ c.moveFree(1, 0, 0, .01f); });
    releases([](Camera& c){ c.toggleMode(); });
    releases([](Camera& c){ c.setPreset({}, 2, 0, 0); });
    Camera cam;
    cam.toggleMode();
    cam.flyPos = {0,.5f,.65f};
    cam.validateFly(&kitchen, SceneBounds::kitchenSpawn);
    check(cam.flyPos == SceneBounds::kitchenSpawn, "spawn recovery");
    cam.flyPos = {0,.55f,-1};
    cam.flyPitch = 0;
    cam.flyYaw = 90;
    cam.zoom(100, &kitchen);
    check(cam.flyPos.z < .03f && kitchen.canStand(cam.flyPos), "wheel through island");
    cam.flyPos = {-3,0,0};
    cam.flyYaw = 0;
    cam.moveFree(1,.1f,0,3,&space);
    check(std::abs(cam.flyPos.x+.2f)<.001f && cam.flyPos.z>.8f, "WASD sliding");
    cam.setPreset({0,1,0},6,39,23);
    Camera orbit = cam;
    cam.moveFree(1,1,1,.5f,&kitchen);
    orbit.moveFree(1,1,1,.5f);
    cam.zoom(2,&kitchen);
    orbit.zoom(2);
    check(cam.position() == orbit.position(),"orbit unaffected");
    check(glfwInit(),"GLFW init");
    glfwWindowHint(GLFW_VISIBLE,GL_FALSE);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    auto* w=glfwCreateWindow(320,240,"module5 test",nullptr,nullptr);
    check(w!=nullptr,"GL context");
    glfwMakeContextCurrent(w);
    check(gladLoadGLLoader((GLADloadproc)glfwGetProcAddress),"GL loader");
    GLuint program=linkProgram("shaders/weather.vert","shaders/weather.frag");
    {
        CourtyardWeather fx(program);
        WeatherKey key;
        Weather mode = Weather::Off;
        glBlendFuncSeparate(GL_ONE,GL_ZERO,GL_ONE,GL_ZERO);
        glBlendEquationSeparate(GL_FUNC_REVERSE_SUBTRACT, GL_FUNC_SUBTRACT);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glm::mat4 view=glm::lookAt(glm::vec3(0,3,12),fx.center,glm::vec3(0,1,0));
        auto proj=glm::perspective(glm::radians(45.f),320.f/240.f,.1f,100.f);
        auto frame=[&](float t,double depth) {
            glClearDepth(depth);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            fx.draw(view,proj,t,mode,1.05f);
            GLint v;
            glGetIntegerv(GL_CURRENT_PROGRAM,&v); check(!v,"program restore");
            glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&v); check(!v,"VAO restore");
            glGetIntegerv(GL_DEPTH_WRITEMASK,&v); check(v,"depth mask restore");
            glGetIntegerv(GL_BLEND_EQUATION_RGB,&v); check(v==GL_FUNC_REVERSE_SUBTRACT,"equation restore");
            glGetIntegerv(GL_BLEND_SRC_RGB,&v); check(v==GL_ONE,"factor restore");
            check(!glIsEnabled(GL_DEPTH_TEST) && !glIsEnabled(GL_BLEND),"GL enable restore");
            std::vector<unsigned char> pixels(320*240*4);
            glReadPixels(0,0,320,240,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            return pixels;
        };
        auto press=[&](bool active,bool capture) {
            key.update(mode,false,active,capture);
            key.update(mode,true,active,capture);
        };
        auto blank=frame(0,1);
        press(false,false);
        key.update(mode,true,true,false);
        check(mode==Weather::Off,"held across scene change");
        press(true,true);
        key.update(mode,true,true,false);
        check(mode==Weather::Off,"keyboard routing");
        press(true,false); key.update(mode,true,true,false);
        check(mode==Weather::Fireflies,"key repeat");
        auto flies=frame(0,1);
        check(flies!=blank && flies!=frame(1,1),"firefly motion");
        check(frame(1,0)==blank,"depth occlusion");
        press(true,false);
        auto snow=frame(0,1);
        check(snow!=flies && snow!=blank && snow!=frame(1,1),"snow motion");
        press(true,false);
        check(frame(1,1)==blank,"off");
        check(glGetError()==GL_NO_ERROR,"OpenGL error");
    }
    glDeleteProgram(program);
    glfwDestroyWindow(w);
    glfwTerminate();
    std::cout << "PASS scene bounds, keyboard, scroll, slide, weather input, motion, occlusion, GL state\n";
}
