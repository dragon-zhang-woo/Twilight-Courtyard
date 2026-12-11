#version 330 core
layout (location = 0) in vec2 aQuadPos;      // [-0.5, 0.5]
layout (location = 1) in vec3 aWorldCenter;  // per-instance
layout (location = 2) in float aSize;        // per-instance
layout (location = 3) in vec4 aColorAlpha;   // per-instance RGB=HDR color, A=alpha

uniform mat4 uView;
uniform mat4 uProj;

out vec2 vUV;
out vec4 vColorAlpha;

void main() {
    vec3 camRight = vec3(uView[0][0], uView[1][0], uView[2][0]);
    vec3 camUp    = vec3(uView[0][1], uView[1][1], uView[2][1]);
    vec3 worldPos = aWorldCenter + camRight * (aQuadPos.x * aSize) + camUp * (aQuadPos.y * aSize);
    vUV = aQuadPos + 0.5;
    vColorAlpha = aColorAlpha;
    gl_Position = uProj * uView * vec4(worldPos, 1.0);
}
