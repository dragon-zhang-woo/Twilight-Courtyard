#version 330 core
out vec2 vUV;

void main() {
    // Full-screen triangle covering NDC [-1, 1] without needing a VBO
    vec2 pos = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    vUV = pos * 0.5 + 0.5;
    gl_Position = vec4(pos, 0.0, 1.0);
}
