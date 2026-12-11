#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 4) in ivec4 aBoneIds;
layout (location = 5) in vec4 aWeights;

layout (location = 2) in vec2 aTexCoord;
out vec2 vTexCoord;
uniform mat4 uModel;
uniform mat4 uLightSpaceMatrix;
uniform int uUseSkinning;
uniform mat4 uBoneMatrices[128];

void main() {
    vTexCoord = aTexCoord;
    vec4 localPos = vec4(aPos, 1.0);
    if (uUseSkinning == 1) {
        mat4 skin = mat4(0.0);
        for (int i = 0; i < 4; ++i) {
            if (aBoneIds[i] >= 0 && aBoneIds[i] < 128) {
                skin += uBoneMatrices[aBoneIds[i]] * aWeights[i];
            }
        }
        localPos = skin * localPos;
    }
    gl_Position = uLightSpaceMatrix * uModel * localPos;
}
