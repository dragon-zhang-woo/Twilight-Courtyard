#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aUV;

uniform mat4 uView;
uniform mat4 uProj;
uniform mat4 uModel;

out vec2 vUV;
out vec3 vWorldPos;
out vec3 vWorldNormal;

void main() {
    vec4 wp = uModel * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    vWorldNormal = normalize(mat3(uModel) * vec3(0.0, 0.0, 1.0));
    vUV = aUV;
    gl_Position = uProj * uView * wp;
}
