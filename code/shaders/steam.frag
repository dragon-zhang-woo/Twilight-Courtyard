#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

in vec2 vUV;
in float vAlpha;

uniform vec3 uSteamTint;

void main() {
    vec2 d = vUV - vec2(0.5);
    float r2 = dot(d, d) * 4.0;
    float soft = exp(-r2 * 2.6) * clamp(1.0 - r2, 0.0, 1.0);
    float a = soft * vAlpha;
    if (a < 0.005) discard;
    FragColor = vec4(uSteamTint, a);
    BrightColor = vec4(0.0);
}
