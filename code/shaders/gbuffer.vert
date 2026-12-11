#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoord;
layout (location = 3) in vec3 aTangent;
layout (location = 4) in ivec4 aBoneIds;
layout (location = 5) in vec4 aWeights;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
uniform int uUseSkinning;
uniform mat4 uBoneMatrices[128];

out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vTexCoord;
out vec3 vTangent;

void main() {
    vec4 localPos = vec4(aPos, 1.0);
    vec3 localNormal = aNormal;
    vec3 localTangent = aTangent;

    if (uUseSkinning == 1) {
        mat4 skin = mat4(0.0);
        for (int i = 0; i < 4; ++i) {
            if (aBoneIds[i] >= 0 && aBoneIds[i] < 128) {
                skin += uBoneMatrices[aBoneIds[i]] * aWeights[i];
            }
        }
        localPos = skin * localPos;
        mat3 skinRot = mat3(skin);
        localNormal = skinRot * localNormal;
        localTangent = skinRot * localTangent;
    }

    vec4 worldPos = uModel * localPos;
    vWorldPos = worldPos.xyz;
    mat3 normalMat = transpose(inverse(mat3(uModel)));
    vNormal = normalize(normalMat * localNormal);
    vTangent = normalize(mat3(uModel) * localTangent);
    vTexCoord = aTexCoord;

    gl_Position = uProj * uView * worldPos;
}
