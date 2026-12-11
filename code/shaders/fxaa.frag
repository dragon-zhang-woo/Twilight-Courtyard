#version 330 core
out vec4 FragColor;
in vec2 vUV;

uniform sampler2D uLdrInput;   // RGB = tone-mapped gamma color, A = luma
uniform int uEnableFXAA;

void main() {
    vec4 center = texture(uLdrInput, vUV);
    if (uEnableFXAA == 0) {
        FragColor = vec4(center.rgb, 1.0);
        return;
    }

    vec2 invRes = 1.0 / vec2(textureSize(uLdrInput, 0));
    float lumaM  = center.a;
    float lumaNW = texture(uLdrInput, vUV + vec2(-1.0, -1.0) * invRes).a;
    float lumaNE = texture(uLdrInput, vUV + vec2( 1.0, -1.0) * invRes).a;
    float lumaSW = texture(uLdrInput, vUV + vec2(-1.0,  1.0) * invRes).a;
    float lumaSE = texture(uLdrInput, vUV + vec2( 1.0,  1.0) * invRes).a;

    float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
    float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));
    float range = lumaMax - lumaMin;

    if (range < max(0.0312, lumaMax * 0.125)) {
        FragColor = vec4(center.rgb, 1.0);
        return;
    }

    vec2 dir;
    dir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));
    dir.y =  ((lumaNW + lumaSW) - (lumaNE + lumaSE));

    float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * 0.25 * 0.125, 1.0 / 128.0);
    float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
    dir = clamp(dir * rcpDirMin, vec2(-8.0), vec2(8.0)) * invRes;

    vec3 rgbA = 0.5 * (
        texture(uLdrInput, vUV + dir * (1.0 / 3.0 - 0.5)).rgb +
        texture(uLdrInput, vUV + dir * (2.0 / 3.0 - 0.5)).rgb);
    vec3 rgbB = rgbA * 0.5 + 0.25 * (
        texture(uLdrInput, vUV + dir * -0.5).rgb +
        texture(uLdrInput, vUV + dir *  0.5).rgb);

    float lumaB = dot(rgbB, vec3(0.299, 0.587, 0.114));
    vec3 finalRgb = (lumaB < lumaMin || lumaB > lumaMax) ? rgbA : rgbB;
    FragColor = vec4(finalRgb, 1.0);
}
