#include "CourtyardWeather.h"
#include <glm/gtc/type_ptr.hpp>

namespace module5 {
CourtyardWeather::CourtyardWeather(GLuint program) : program_(program) {
    glGenVertexArrays(1,&vao_);
    view_=glGetUniformLocation(program,"view");
    proj_=glGetUniformLocation(program,"projection");
    time_=glGetUniformLocation(program,"seconds");
    snow_=glGetUniformLocation(program,"snow");
    center_=glGetUniformLocation(program,"center");
    size_=glGetUniformLocation(program,"halfSize");
    threshold_=glGetUniformLocation(program,"threshold");
    radius_=glGetUniformLocation(program,"radius");
}
CourtyardWeather::~CourtyardWeather() { glDeleteVertexArrays(1,&vao_); }

void WeatherKey::update(Weather& mode, bool pressed, bool courtyardActive, bool uiCapturesKeyboard) {
    if (pressed && !held && courtyardActive && !uiCapturesKeyboard) {
        switch (mode) {
        case Weather::Off: mode=Weather::Fireflies; break;
        case Weather::Fireflies: mode=Weather::Snow; break;
        case Weather::Snow: mode=Weather::Off; break;
        }
    }
    held=pressed;
}

void CourtyardWeather::draw(const glm::mat4& view, const glm::mat4& projection, float seconds,
                            Weather mode, float threshold) const {
    if (mode==Weather::Off) return;
    GLint program, vao, srcRGB, dstRGB, srcAlpha, dstAlpha, eqRGB, eqAlpha;
    GLboolean depthWrite;
    const auto blend=glIsEnabled(GL_BLEND), depth=glIsEnabled(GL_DEPTH_TEST);
    glGetIntegerv(GL_CURRENT_PROGRAM,&program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);
    glGetIntegerv(GL_BLEND_SRC_RGB,&srcRGB);
    glGetIntegerv(GL_BLEND_DST_RGB,&dstRGB);
    glGetIntegerv(GL_BLEND_SRC_ALPHA,&srcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA,&dstAlpha);
    glGetIntegerv(GL_BLEND_EQUATION_RGB,&eqRGB);
    glGetIntegerv(GL_BLEND_EQUATION_ALPHA,&eqAlpha);
    glGetBooleanv(GL_DEPTH_WRITEMASK,&depthWrite);

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFuncSeparate(GL_SRC_ALPHA,mode==Weather::Snow ? GL_ONE_MINUS_SRC_ALPHA : GL_ONE,GL_ZERO,GL_ONE);
    glUseProgram(program_);
    glUniformMatrix4fv(view_,1,GL_FALSE,glm::value_ptr(view));
    glUniformMatrix4fv(proj_,1,GL_FALSE,glm::value_ptr(projection));
    glUniform3fv(center_,1,glm::value_ptr(center));
    glUniform3fv(size_,1,glm::value_ptr(halfSize));
    glUniform1f(threshold_,threshold);
    glUniform1f(radius_,particleRadius);
    glUniform1f(time_,seconds);
    glUniform1i(snow_,mode==Weather::Snow);
    glBindVertexArray(vao_);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,mode==Weather::Snow ? 1024 : 192);

    glBindVertexArray(vao);
    glUseProgram(program);
    glBlendFuncSeparate(srcRGB,dstRGB,srcAlpha,dstAlpha);
    glBlendEquationSeparate(eqRGB,eqAlpha);
    if (!blend) glDisable(GL_BLEND);
    glDepthMask(depthWrite);
    if (!depth) glDisable(GL_DEPTH_TEST);
}
} // namespace module5
