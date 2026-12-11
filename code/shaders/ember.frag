#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

in vec2 vUV;
in vec4 vColorAlpha;

uniform float uBloomThreshold;

void main() {
    vec2 d = vUV - vec2(0.5);
    float r2 = dot(d, d) * 4.0;
    if (r2 >= 1.0) discard;
    // Hot bright pin core + soft radial glow
    float core = exp(-r2 * 5.2);
    float halo = exp(-r2 * 2.1) * (1.0 - r2);
    float alpha = clamp((core * 0.85 + halo * 0.45) * vColorAlpha.a, 0.0, 1.0);
    if (alpha < 0.01) discard;
    vec3 col = vColorAlpha.rgb * (0.65 + 0.85 * core);
    FragColor = vec4(col, alpha);
    float lum = dot(col * alpha, vec3(0.2126, 0.7152, 0.0722));
    BrightColor = (lum > uBloomThreshold * 0.65) ? vec4(col * alpha, 1.0) : vec4(0.0);
}
