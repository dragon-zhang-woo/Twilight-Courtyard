#version 330 core
out float FragColor;
in vec2 vUV;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D uNoiseTex;

uniform mat4 uView;
uniform mat4 uProj;
uniform vec2 uNoiseScale;
uniform vec3 uSamples[32];
uniform float uRadius;
uniform float uBias;
uniform float uPower;

void main() {
    vec4 posW = texture(gPosition, vUV);
    if (posW.a < 0.5) {
        FragColor = 1.0;
        return;
    }

    vec3 fragPos = (uView * vec4(posW.rgb, 1.0)).xyz;
    vec3 worldNormal = normalize(texture(gNormal, vUV).rgb);
    vec3 normal = mat3(uView) * worldNormal;
    vec3 randVec = normalize(vec3(texture(uNoiseTex, vUV * uNoiseScale).xy * 2.0 - 1.0, 0.0));

    vec3 tangent   = normalize(randVec - normal * dot(randVec, normal));
    vec3 bitangent = cross(normal, tangent);
    mat3 TBN       = mat3(tangent, bitangent, normal);

    float occlusion = 0.0;
    for (int i = 0; i < 32; ++i) {
        vec3 samplePos = fragPos + (TBN * uSamples[i]) * uRadius;
        vec4 offset = uProj * vec4(samplePos, 1.0);
        offset.xyz /= offset.w;
        vec2 sampleUV = offset.xy * 0.5 + 0.5;
        if (sampleUV.x < 0.0 || sampleUV.x > 1.0 || sampleUV.y < 0.0 || sampleUV.y > 1.0) continue;

        vec4 sPosW = texture(gPosition, sampleUV);
        // A rounded UV on a grazing floor can pass the depth test against its own plane.
        if (sPosW.a < 0.5 || dot(worldNormal, sPosW.xyz - posW.xyz) <= 0.001) continue;
        float sampleDepth = (uView * vec4(sPosW.rgb, 1.0)).z;

        float rangeCheck = smoothstep(0.0, 1.0, uRadius / max(abs(fragPos.z - sampleDepth), 1e-4));
        occlusion += (sampleDepth >= samplePos.z + uBias ? 1.0 : 0.0) * rangeCheck;
    }

    float ao = 1.0 - (occlusion / 32.0);
    FragColor = pow(clamp(ao, 0.0, 1.0), uPower);
}
