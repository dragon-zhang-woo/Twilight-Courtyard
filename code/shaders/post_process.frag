#version 330 core
out vec4 FragColor;
in vec2 vUV;

uniform sampler2D uHdrBuffer;
uniform sampler2D uDepthTex;
uniform sampler2D uBloomBlur;
uniform int uEnableBloom;
uniform float uBloomStrength;
uniform float uExposure;
uniform int uIsDebugView;


// Cinematic colour grade. Every uniform defaults to a neutral value, so the
// image is bit-for-bit identical to the original grade until a slider moves.
uniform float uTemperature;       // -1 cool .. +1 warm
uniform float uContrast;          // 0.5 .. 1.5
uniform float uSaturation;        // 0 .. 2
uniform float uVignetteStrength;  // 0 .. 2.5 (1.0 == original 0.10 falloff)
uniform float uVignetteRadius;    // >1 pushes the darkening toward the corners

// Cinematic depth of field
uniform int uEnableDoF;
uniform float uFocusDistance;     // metres
uniform float uAperture;          // blur radius outside the focal plane
uniform float uNear;
uniform float uFar;

// ---------------------------------------------------------------- helpers
vec3 acesToneMap(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

float luma(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }


// White-balance shift applied in linear space.
// Positive = warm (boost red, cut blue), negative = cool (moonlight).
vec3 applyTemperature(vec3 c, float t) {
    if (t == 0.0) return c;
    // +1 -> (1.18, 1.00, 0.80)  golden hour
    // -1 -> (0.82, 0.96, 1.22)  cool moonlight
    vec3 warmTint = vec3(1.18, 1.0, 0.80);
    vec3 coolTint = vec3(0.82, 0.96, 1.22);
    vec3 tint = (t > 0.0) ? mix(vec3(1.0), warmTint, t) : mix(vec3(1.0), coolTint, -t);
    return c * tint;
}

// Contrast around a mid-grey pivot so overall brightness is preserved.
vec3 applyContrast(vec3 c, float k) {
    if (k == 1.0) return c;
    return clamp((c - 0.5) * k + 0.5, 0.0, 1.0);
}

// Saturation via luminance-preserving lerp toward grey.
vec3 applySaturation(vec3 c, float s) {
    if (s == 1.0) return c;
    return clamp(mix(vec3(luma(c)), c, s), 0.0, 1.0);
}

// Linearise the hardware depth buffer value.
float lineariseDepth(float z, float near, float far) {
    float ndc = z * 2.0 - 1.0;
    return (2.0 * near * far) / (far + near - ndc * (far - near));
}

// 12-tap golden-angle spiral, reused for the DoF gather.
const int kDofTaps = 12;

void main() {
    vec3 hdr = texture(uHdrBuffer, vUV).rgb;
    if (uIsDebugView == 1) {
        vec3 dbg = pow(clamp(hdr, 0.0, 1.0), vec3(1.0 / 2.2));
        float luma = dot(dbg, vec3(0.299, 0.587, 0.114));
        FragColor = vec4(dbg, luma);
        return;
    }

    if (uEnableBloom == 1) {
        vec3 bloom = texture(uBloomBlur, vUV).rgb;
        hdr += bloom * uBloomStrength;
    }

    if (uEnableDoF == 1) {
        float centerDepth = lineariseDepth(texture(uDepthTex, vUV).r, uNear, uFar);
        // Circle of confusion: zero at the focal plane, growing with |z - focus|.
        float coc = clamp(abs(centerDepth - uFocusDistance) / max(uFocusDistance, 0.001), 0.0, 1.0);
        float radius = coc * uAperture * 6.0;

        if (radius > 0.35) {
            vec2 texel = 1.0 / vec2(textureSize(uHdrBuffer, 0));
            vec3 accum = hdr;
            float weightSum = 1.0;
            const float GOLDEN_ANGLE = 2.39996323;

            for (int i = 0; i < kDofTaps; ++i) {
                float fi = float(i) + 0.5;
                float r = sqrt(fi / float(kDofTaps)) * radius;
                float theta = fi * GOLDEN_ANGLE;
                vec2 offset = vec2(cos(theta), sin(theta)) * r * texel;

                vec3 sampleColor = texture(uHdrBuffer, vUV + offset).rgb;
                float sampleDepth = lineariseDepth(texture(uDepthTex, vUV + offset).r, uNear, uFar);
                float sampleCoc = clamp(abs(sampleDepth - uFocusDistance) / max(uFocusDistance, 0.001), 0.0, 1.0)
                                  * uAperture * 6.0;

                // Reject samples that are nearer than the centre pixel but whose own
                // circle of confusion does not reach us: a sharp foreground object must
                // not bleed into a blurred background (classic "halo" artefact).
                //
                // Keep the sample only when  distance <= sampleCoc, i.e. its blur circle
                // is large enough to actually cover this pixel.
                float distPixels = r;
                float depthWeight = (sampleDepth < centerDepth)
                    ? step(distPixels, sampleCoc)   // 1 when distPixels <= sampleCoc
                    : 1.0;

                float w = depthWeight / (1.0 + r);
                accum += sampleColor * w;
                weightSum += w;
            }
            hdr = accum / weightSum;
        }
    }

    // -------------------------------------------------------------- TONE MAP
    vec3 mapped = acesToneMap(hdr * uExposure);

    mapped = applyTemperature(mapped, uTemperature);
    mapped = applyContrast(mapped, uContrast);
    mapped = applySaturation(mapped, uSaturation);

    // Keep the original pre-gamma falloff and FXAA luminance at neutral settings.
    vec2 centered = vUV * 2.0 - 1.0;
    float vig = 1.0 - dot(centered, centered) * 0.10;
    if (uVignetteStrength == 1.0 && uVignetteRadius == 1.0)
        mapped *= clamp(vig, 0.80, 1.0);
    else
        mapped *= clamp(1.0 - dot(centered, centered) * 0.10 * uVignetteStrength /
                         (uVignetteRadius * uVignetteRadius), 0.35, 1.0);

    vec3 gamma = pow(mapped, vec3(1.0 / 2.2));
    float luma = dot(gamma, vec3(0.299, 0.587, 0.114));
    FragColor = vec4(gamma, luma);
}
