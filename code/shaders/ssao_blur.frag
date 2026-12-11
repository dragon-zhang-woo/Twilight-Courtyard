#version 330 core
out float FragColor;
in vec2 vUV;

uniform sampler2D uSsaoInput;
uniform sampler2D gNormal;
uniform sampler2D gPosition;

void main() {
    vec4 centerPos = texture(gPosition, vUV);
    if (centerPos.a < 0.5) {
        FragColor = 1.0;
        return;
    }
    vec3 centerN = normalize(texture(gNormal, vUV).rgb);
    vec2 texel = 1.0 / vec2(textureSize(uSsaoInput, 0));

    float sum = 0.0;
    float weightSum = 0.0;
    for (int x = -2; x <= 2; ++x) {
        for (int y = -2; y <= 2; ++y) {
            vec2 uv = vUV + vec2(x, y) * texel;
            vec4 p = texture(gPosition, uv);
            if (p.a < 0.5) continue;
            vec3 n = normalize(texture(gNormal, uv).rgb);
            float nWeight = pow(max(dot(centerN, n), 0.0), 8.0);
            float dWeight = exp(-length(p.rgb - centerPos.rgb) * 4.5);
            float w = max(nWeight * dWeight, 0.001);
            sum += texture(uSsaoInput, uv).r * w;
            weightSum += w;
        }
    }
    FragColor = sum / max(weightSum, 1e-4);
}
