#version 330 core
layout (location = 0) out vec4 gPosition;       // RGB = WorldPos, A = 1.0 (valid geometry)
layout (location = 1) out vec4 gNormal;         // RGB = WorldNormal, A = AO
layout (location = 2) out vec4 gAlbedoRough;    // RGB = Linear Albedo, A = Roughness
layout (location = 3) out vec4 gEmissiveMetal;  // RGB = HDR Emissive, A = Metallic

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vTexCoord;
in vec3 vTangent;

uniform sampler2D uAlbedoMap;
uniform sampler2D uNormalMap;
uniform sampler2D uOrmMap;
uniform sampler2D uEmissiveMap;

uniform int uAlphaMask;
uniform float uAlphaCutoff;
uniform float uBaseAlpha;
uniform int uDoubleSided;
uniform vec3 uBaseColor;
uniform vec3 uEmissiveColor;
uniform float uRoughness;
uniform float uMetallic;
uniform int uHasNormalMap;
uniform int uHasOrmMap;
uniform int uHasEmissiveMap;
uniform float uEmissiveScale;

void main() {
    vec4 texel = texture(uAlbedoMap, vTexCoord);
    if (uAlphaMask != 0 && texel.a * uBaseAlpha < uAlphaCutoff) discard;
    vec3 albedo = texel.rgb * uBaseColor;

    vec3 N = normalize(vNormal);
    if (uHasNormalMap == 1) {
        vec3 T = vTangent;
        if (length(T) > 1e-4) {
            T = normalize(T - dot(T, N) * N);
            vec3 B = cross(N, T);
            vec3 mapN = texture(uNormalMap, vTexCoord).xyz * 2.0 - 1.0;
            N = normalize(mat3(T, B, N) * mapN);
        }
    }

    if (uDoubleSided != 0 && !gl_FrontFacing) N = -N;
    float ao = 1.0;
    float roughness = clamp(uRoughness, 0.05, 1.0);
    float metallic = clamp(uMetallic, 0.0, 1.0);
    if (uHasOrmMap == 1) {
        vec3 orm = texture(uOrmMap, vTexCoord).rgb;
        ao = clamp(orm.r, 0.25, 1.0);
        roughness = clamp(orm.g * uRoughness, 0.05, 1.0);
        metallic = clamp(orm.b * uMetallic, 0.0, 1.0);
    }

    vec3 emissive = uEmissiveColor;
    if (uHasEmissiveMap == 1) {
        vec3 emTex = texture(uEmissiveMap, vTexCoord).rgb;
        emissive = (length(uEmissiveColor) > 1e-3) ? (emTex * uEmissiveColor) : emTex;
    }
    emissive *= uEmissiveScale;

    gPosition = vec4(vWorldPos, 1.0);
    gNormal = vec4(N, ao);
    gAlbedoRough = vec4(albedo, roughness);
    gEmissiveMetal = vec4(emissive, metallic);
}
