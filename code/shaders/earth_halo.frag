#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

in vec3 vWorldPos;
in vec3 vNormal;

uniform vec3 uViewPos;
uniform vec3 uSunDir;
uniform vec3 uAtmoColor;

void main() {
    // Rendered on backfaces of slightly larger outer atmosphere sphere
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uViewPos - vWorldPos);
    vec3 L = normalize(uSunDir);

    // At the silhouette edge dot(-N, V) approaches 0; inward it grows toward 1
    float rim = clamp(dot(-N, V), 0.0, 1.0);
    float glow = pow(rim, 3.2) * (0.55 + 0.75 * smoothstep(-0.55, 0.50, dot(N, L)));
    vec3 col = uAtmoColor * glow * 1.45;
    FragColor = vec4(col, 1.0);
    BrightColor = vec4(col * 0.75, 1.0);
}
