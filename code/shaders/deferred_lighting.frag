#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

in vec2 vUV;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D gAlbedoRough;
uniform sampler2D gEmissiveMetal;
uniform sampler2D uShadowMap;
uniform samplerCube uSkybox;
uniform sampler2D uSsaoMap;
uniform sampler2D uShafts;
uniform float uScatter;

uniform vec3 uViewPos;
uniform mat4 uLightSpaceMatrix;

// Directional key light light
uniform vec3 uDirLightDir;      // direction FROM scene TOWARD light
uniform vec3 uDirLightColor;
uniform float uDirLightIntensity;

// Ambient hemisphere
uniform vec3 uSkyAmbient;
uniform vec3 uGroundAmbient;
uniform float uAmbientIntensity;
uniform float uSkyReflectBlend;

// Deferred point lights
const int MAX_POINT_LIGHTS = 24;
uniform int uNumPointLights;
uniform vec3 uPointLightPos[MAX_POINT_LIGHTS];
uniform vec3 uPointLightColor[MAX_POINT_LIGHTS];
uniform float uPointLightRadius[MAX_POINT_LIGHTS];

// Controls
uniform bool uSpotEnabled, uOverrideMaterial;
uniform vec3 uSpotPos, uSpotDir, uSpotRadiance;
uniform float uSpotRadius, uSpotInnerCos, uSpotOuterCos, uIblScale;
uniform vec2 uMaterial;
uniform int uUsePBR;
uniform int uSoftShadows;
uniform int uEnableShadows;
uniform int uEnableSSAO;
uniform int uDebugView;         // 0=Final, 1=Albedo, 2=Normal, 3=Pos, 4=Rough/Metal, 5=Emissive, 6=Shadow, 7=SSAO
uniform float uBloomThreshold;

const float PI = 3.14159265359;

// 16-tap Poisson Disk for silky smooth 4096px soft shadows
const vec2 kPoissonDisk[16] = vec2[](
    vec2(-0.94201624, -0.39906216), vec2( 0.94558609, -0.76890725),
    vec2(-0.09418410, -0.92938870), vec2( 0.34495938,  0.29387760),
    vec2(-0.91588581,  0.45771432), vec2(-0.81544232, -0.87912464),
    vec2(-0.38277543,  0.27676845), vec2( 0.97484398,  0.75648379),
    vec2( 0.44323325, -0.97511554), vec2( 0.53742981, -0.47373420),
    vec2(-0.26496911, -0.41893023), vec2( 0.79197514,  0.19090188),
    vec2(-0.24188840,  0.99706507), vec2(-0.81409955,  0.91437590),
    vec2( 0.19984126,  0.78641367), vec2( 0.14383161, -0.14100790)
);

// ---------------- 4096px Rotated Poisson-Disk Soft Shadow ----------------
float calcShadow(vec3 worldPos, vec3 N, vec3 L) {
    if (uEnableShadows == 0) return 0.0;
    float ndotl = max(dot(N, L), 0.0);
    vec3 biasedPos = worldPos + N * mix(0.022, 0.007, ndotl);
    vec4 lsPos = uLightSpaceMatrix * vec4(biasedPos, 1.0);
    vec3 proj = lsPos.xyz / lsPos.w;
    proj = proj * 0.5 + 0.5;
    if (proj.z > 1.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0)
        return 0.0;

    float bias = max(0.0014 * (1.0 - ndotl), 0.0003);
    if (uSoftShadows == 0) {
        float closest = texture(uShadowMap, proj.xy).r;
        return (proj.z - bias > closest) ? 1.0 : 0.0;
    }
    vec2 texel = 1.0 / vec2(textureSize(uShadowMap, 0));

    // Per-pixel random rotation breaks up Poisson banding
    float angle = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) * 6.2831853;
    float ca = cos(angle), sa = sin(angle);
    mat2 rot = mat2(ca, -sa, sa, ca);

    float shadow = 0.0;
    float spread = 2.6;
    for (int i = 0; i < 16; ++i) {
        vec2 off = (rot * kPoissonDisk[i]) * texel * spread;
        float pcfDepth = texture(uShadowMap, proj.xy + off).r;
        shadow += (proj.z - bias > pcfDepth) ? 1.0 : 0.0;
    }
    return shadow / 16.0;
}

// ---------------- Cook-Torrance PBR BRDF ----------------
float distributionGGX(vec3 N, vec3 H, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float denom = (NdotH * NdotH * (a2 - 1.0) + 1.0);
    return a2 / max(PI * denom * denom, 1e-6);
}

float geometrySchlickGGX(float NdotV, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / max(NdotV * (1.0 - k) + k, 1e-6);
}

float geometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    return geometrySchlickGGX(max(dot(N, V), 0.0), roughness) *
           geometrySchlickGGX(max(dot(N, L), 0.0), roughness);
}

vec3 fresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 fresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness) {
    return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 evalPBR(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo, float roughness, float metallic) {
    float NdotL = max(dot(N, L), 0.0);
    if (NdotL <= 0.0) return vec3(0.0);
    vec3 H = normalize(V + L);
    vec3 F0 = mix(vec3(0.04), albedo, metallic);

    float D = distributionGGX(N, H, roughness);
    float G = geometrySmith(N, V, L, roughness);
    vec3 F = fresnelSchlick(max(dot(H, V), 0.0), F0);

    vec3 spec = (D * G * F) / max(4.0 * max(dot(N, V), 0.0) * NdotL, 1e-4);
    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
    return (kD * albedo / PI + spec) * radiance * NdotL;
}

// ---------------- Blinn-Phong ----------------
vec3 evalBlinnPhong(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo, float roughness, float metallic) {
    float NdotL = max(dot(N, L), 0.0);
    if (NdotL <= 0.0) return vec3(0.0);
    vec3 H = normalize(V + L);
    float shininess = mix(128.0, 8.0, roughness);
    float specPow = pow(max(dot(N, H), 0.0), shininess);
    vec3 specTint = mix(vec3(0.28), albedo, metallic);
    vec3 diff = (albedo / PI) * (1.0 - 0.65 * metallic);
    return (diff * NdotL + specTint * specPow * (0.18 + 0.55 * (1.0 - roughness))) * radiance;
}

void main() {
    vec4 posSample = texture(gPosition, vUV);
    if (posSample.a < 0.5) {
        FragColor = vec4(0.0, 0.0, 0.0, 1.0);
        BrightColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    vec3 worldPos = posSample.rgb;
    vec4 normSample = texture(gNormal, vUV);
    vec3 N = normalize(normSample.rgb);
    float matAo = normSample.a;
    float ssao = (uEnableSSAO == 1) ? texture(uSsaoMap, vUV).r : 1.0;
    float ao = matAo * ssao;

    vec4 albRough = texture(gAlbedoRough, vUV);
    vec3 albedo = albRough.rgb;
    float roughness = clamp(albRough.a, 0.05, 1.0);

    vec4 emMetal = texture(gEmissiveMetal, vUV);
    vec3 emissive = emMetal.rgb;
    float metallic = clamp(emMetal.a, 0.0, 1.0);

    vec3 Ldir = normalize(uDirLightDir);
    float shadow = calcShadow(worldPos, N, Ldir);

    // Debug views
    if (uDebugView == 1) { FragColor = vec4(albedo, 1.0); BrightColor = vec4(0.0); return; }
    if (uDebugView == 2) { FragColor = vec4(N * 0.5 + 0.5, 1.0); BrightColor = vec4(0.0); return; }
    if (uDebugView == 3) { FragColor = vec4(fract(worldPos * 0.25), 1.0); BrightColor = vec4(0.0); return; }
    if (uDebugView == 4) { FragColor = vec4(roughness, ao * 0.35, metallic, 1.0); BrightColor = vec4(0.0); return; }
    if (uDebugView == 5) { FragColor = vec4(emissive, 1.0); BrightColor = vec4(0.0); return; }
    if (uDebugView == 6) { FragColor = vec4(vec3(1.0 - shadow), 1.0); BrightColor = vec4(0.0); return; }
    if (uDebugView == 7) { FragColor = vec4(vec3(ssao), 1.0); BrightColor = vec4(0.0); return; }

    // Keep the authored G-buffer and diagnostic views intact.
    if (uOverrideMaterial) {
        roughness = clamp(uMaterial.x, 0.04, 1.0);
        metallic = clamp(uMaterial.y, 0.0, 1.0);
    }
    vec3 V = normalize(uViewPos - worldPos);
    vec3 Lo = vec3(0.0);

    // 1. Directional key light light with 4096px Poisson soft shadow
    vec3 dirRad = uDirLightColor * uDirLightIntensity;
    vec3 dirContrib = (uUsePBR == 1)
        ? evalPBR(N, V, Ldir, dirRad, albedo, roughness, metallic)
        : evalBlinnPhong(N, V, Ldir, dirRad, albedo, roughness, metallic);
    Lo += dirContrib * (1.0 - shadow);

    // 2. Deferred Multi-Point Lights (soft contact grounding via subtle SSAO modulation)
    float localAo = mix(1.0, ssao, 0.35);
    for (int i = 0; i < uNumPointLights && i < MAX_POINT_LIGHTS; ++i) {
        vec3 toLight = uPointLightPos[i] - worldPos;
        float dist = length(toLight);
        float radius = max(uPointLightRadius[i], 0.1);
        if (dist >= radius) continue;

        vec3 L = toLight / max(dist, 1e-4);
        float falloff = clamp(1.0 - pow(dist / radius, 4.0), 0.0, 1.0);
        float atten = (falloff * falloff) / (dist * dist + 0.22);
        vec3 rad = uPointLightColor[i] * atten * localAo;

        Lo += (uUsePBR == 1)
            ? evalPBR(N, V, L, rad, albedo, roughness, metallic)
            : evalBlinnPhong(N, V, L, rad, albedo, roughness, metallic);
    }

    if (uSpotEnabled) {
        vec3 delta = uSpotPos - worldPos;
        float d = length(delta);
        if (d > 0.0001 && d < uSpotRadius) {
            vec3 L = delta / d;
            float cone = smoothstep(uSpotOuterCos, uSpotInnerCos, dot(-L, uSpotDir));
            float falloff = 1.0 - pow(d / uSpotRadius, 4.0);
            vec3 rad = uSpotRadiance * (cone * falloff * falloff * localAo / (d*d + 0.22));
            Lo += uUsePBR == 1 ? evalPBR(N,V,L,rad,albedo,roughness,metallic)
                               : evalBlinnPhong(N,V,L,rad,albedo,roughness,metallic);
        }
    }

    // 3. Hemisphere + Warm Interior-Blended Skybox IBL modulated by SSAO
    vec3 hemi = mix(uGroundAmbient, uSkyAmbient, N.y * 0.5 + 0.5) * uAmbientIntensity;
    vec3 ambient;
    if (uUsePBR == 1) {
        vec3 F0 = mix(vec3(0.04), albedo, metallic);
        vec3 F = fresnelSchlickRoughness(max(dot(N, V), 0.0), F0, roughness);
        vec3 kD = (1.0 - F) * (1.0 - metallic);
        vec3 R = reflect(-V, N);
        vec3 skyRefl = textureLod(uSkybox, R, mix(2.5, 6.5, roughness)).rgb;
        vec3 warmIndoorBounce = mix(vec3(0.36, 0.24, 0.14), vec3(0.75, 0.58, 0.38), R.y * 0.5 + 0.5);
        vec3 envRefl = mix(warmIndoorBounce, skyRefl, clamp(uSkyReflectBlend, 0.0, 1.0));
        vec3 specIBL = envRefl * F * (0.35 + 0.55 * (1.0 - roughness));
        ambient = (kD * albedo * hemi + specIBL) * ao;
    } else {
        ambient = albedo * hemi * ao;
    }

    if (uIblScale != 1.0) ambient *= uIblScale;
    vec3 color = ambient + Lo + emissive;
    if (uScatter > 0.0) {
        // Reject neighbours across depth discontinuities, especially at the fox silhouette.
        vec2 dx = 0.5 / vec2(textureSize(uShafts,0));
        float dist = length(worldPos-uViewPos);
        float sum = 0.0, weight = 0.0;
        for (int i=0; i<4; ++i) {
            vec2 tap = vUV + dx*vec2((i&1)*2-1,(i>>1)*2-1);
            vec2 s = texture(uShafts,tap).rg;
            float w = 1.0/(1.0+12.0*abs(s.y-dist));
            sum += w*s.x;
            weight += w;
        }
        color += uDirLightColor * (uScatter * sum / max(weight,0.15));
    }
    FragColor = vec4(color, 1.0);

    float brightness = dot(color, vec3(0.2126, 0.7152, 0.0722));
    BrightColor = (brightness > uBloomThreshold) ? vec4(color, 1.0) : vec4(0.0, 0.0, 0.0, 1.0);
}
