#version 330 core
out vec4 FragColor;
in vec2 vUV;

uniform sampler2D uHdrBuffer;
uniform sampler2D uBloomBlur;
uniform int uEnableBloom;
uniform float uBloomStrength;
uniform float uExposure;
uniform int uIsDebugView;

vec3 acesToneMap(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec3 hdr = texture(uHdrBuffer, vUV).rgb;
    if (uIsDebugView == 1) {
        vec3 dbg = pow(clamp(hdr, 0.0, 1.0), vec3(1.0 / 2.2));
        float luma = dot(dbg, vec3(0.299, 0.587, 0.114));
        FragColor = vec4(dbg, luma);
        return;
    }

    if (uEnableBloom == 1) {
        vec3 bloom = texture(uBloomBlur, vUV).rgb;
        hdr += bloom * uBloomStrength;
    }

    vec3 mapped = acesToneMap(hdr * uExposure);

    // Subtle cozy vignette
    vec2 centered = vUV * 2.0 - 1.0;
    float vig = 1.0 - dot(centered, centered) * 0.10;
    mapped *= clamp(vig, 0.80, 1.0);

    vec3 gamma = pow(mapped, vec3(1.0 / 2.2));
    float luma = dot(gamma, vec3(0.299, 0.587, 0.114));
    FragColor = vec4(gamma, luma);
}
