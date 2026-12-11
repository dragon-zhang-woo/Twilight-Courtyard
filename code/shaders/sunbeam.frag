#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

in vec2 vUV;
in vec3 vWorldPos;
in vec3 vWorldNormal;

uniform vec3 uViewPos;
uniform vec3 uBeamColor;
uniform float uBeamIntensity;

void main() {
    // vUV.x = along the beam length (0 at window, 1 into room)
    // vUV.y = across beam width (0..1)
    float lengthFade = smoothstep(0.0, 0.12, vUV.x) * pow(clamp(1.0 - vUV.x, 0.0, 1.0), 1.65);
    float edgeFade = sin(clamp(vUV.y, 0.0, 1.0) * 3.14159265);
    edgeFade = pow(edgeFade, 1.7);

    // Soft grazing-angle fade so the translucent plane never looks like a hard card
    vec3 V = normalize(uViewPos - vWorldPos);
    float facing = pow(abs(dot(normalize(vWorldNormal), V)), 0.65);

    float alpha = lengthFade * edgeFade * facing * uBeamIntensity;
    if (alpha < 0.002) discard;
    FragColor = vec4(uBeamColor * alpha, alpha);
    BrightColor = vec4(0.0);
}
