#version 330 core
in vec2 vTexCoord;
uniform sampler2D uAlbedoMap;
uniform int uAlphaMask;
uniform float uAlphaCutoff;
uniform float uBaseAlpha;
void main() {
    if (uAlphaMask != 0 && texture(uAlbedoMap, vTexCoord).a * uBaseAlpha < uAlphaCutoff) discard;
}
