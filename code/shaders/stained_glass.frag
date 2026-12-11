#version 330 core
in vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;

layout (location = 0) out vec4 color;
layout (location = 1) out vec4 bright;

uniform samplerCube uSkyA;
uniform samplerCube uSkyB;
uniform vec3 uEye;
uniform vec3 uSun;
uniform vec3 uSunRadiance;
uniform vec3 uSkyAmbient;
uniform float uBlend;
uniform float uLampScale;
uniform float uThreshold;
uniform float uVibrancy;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float vnoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1.0, 0.0)), u.x),
               mix(hash21(i + vec2(0.0, 1.0)), hash21(i + vec2(1.0, 1.0)), u.x), u.y);
}

float fbm(vec2 p) {
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 4; ++i) {
        v += a * vnoise(p);
        p = p * 2.03 + vec2(7.3, 11.9);
        a *= 0.5;
    }
    return v;
}

void main() {
    // vUV.x in [0, 16) -> 16 cathedral bays; vUV.y < 0 is drum clerestory, [0..1] is main ribbed dome
    float bayIdx = floor(vUV.x);
    float u = fract(vUV.x);
    float cx = abs(u - 0.5) * 2.0;  // 0 at bay center, 1 at stone rib
    float t = vUV.y;

    // Antique hand-blown cathedral glass thickness & mineral mottling
    float glassWarp = fbm(vec2(vUV.x * 3.5, t * 14.0));
    float fineRipple = vnoise(vec2(vUV.x * 16.0, t * 48.0));

    // Rich jewel-toned Gothic stained-glass palette (linear HDR-ready chromatic saturation)
    vec3 ruby      = vec3(0.96, 0.08, 0.16);
    vec3 crimson   = vec3(0.88, 0.06, 0.34);
    vec3 amberGold = vec3(1.00, 0.66, 0.07);
    vec3 sapphire  = vec3(0.07, 0.24, 0.96);
    vec3 turquoise = vec3(0.05, 0.74, 0.80);
    vec3 emerald   = vec3(0.06, 0.78, 0.30);
    vec3 amethyst  = vec3(0.58, 0.12, 0.92);

    vec3 glassCol = sapphire;
    float leadMask = 0.0;
    float alt = mod(bayIdx, 2.0);

    if (t < 0.0) {
        // Clerestory drum arched stained-glass windows (t in [-1, 0))
        float tv = t + 1.0;
        float archDist = length(vec2(cx * 0.85, max(tv - 0.58, 0.0) * 1.45));
        bool inArch = (tv < 0.58) || (archDist < 0.62);
        vec2 cell = fract(vec2(u * 4.0, tv * 4.0));
        float qLine = min(min(cell.x, 1.0 - cell.x), min(cell.y, 1.0 - cell.y));
        leadMask = max(leadMask, 1.0 - smoothstep(0.03, 0.065, qLine));
        leadMask = max(leadMask, 1.0 - smoothstep(0.025, 0.055, abs(archDist - 0.62)));
        if (inArch) {
            glassCol = (alt < 0.5) ? mix(sapphire, turquoise, tv) : mix(ruby, amberGold, tv * 0.85);
            if (cx < 0.28 && tv > 0.25 && tv < 0.78) glassCol = amberGold;
        } else {
            glassCol = mix(amethyst, ruby, alt);
        }
    } else {
        // Main 3-tier Gothic Dome Panels aligned cleanly with the 3D purlin rings at t = 0.28, 0.58, 0.84!
        int tier = (t < 0.28) ? 0 : ((t < 0.58) ? 1 : ((t < 0.84) ? 2 : 3));
        float t0 = (tier == 0) ? 0.00 : ((tier == 1) ? 0.28 : ((tier == 2) ? 0.58 : 0.84));
        float t1 = (tier == 0) ? 0.28 : ((tier == 1) ? 0.58 : ((tier == 2) ? 0.84 : 1.00));
        float v = clamp((t - t0) / max(t1 - t0, 0.001), 0.0, 1.0);

        // Diamond & pointed gothic lancet tracery coordinates inside each bay panel
        float dArch = abs(cx + v - 1.0);
        float dLow  = abs(cx - v);
        float roseD = length(vec2((u - 0.5) * 1.35, (v - 0.54) * 1.15));
        float ang   = atan(v - 0.54, (u - 0.5) * 1.35);
        float petal = 0.26 + 0.055 * cos(ang * 8.0);
        float innerRose = 0.13 + 0.025 * cos(ang * 8.0 + 0.39);

        // Soldered dark lead came borders & rosette leadwork
        leadMask = max(leadMask, 1.0 - smoothstep(0.022, 0.048, min(cx, 1.0 - cx)));
        leadMask = max(leadMask, 1.0 - smoothstep(0.022, 0.048, min(v, 1.0 - v)));
        leadMask = max(leadMask, 1.0 - smoothstep(0.020, 0.046, dArch));
        leadMask = max(leadMask, 1.0 - smoothstep(0.018, 0.042, dLow));
        leadMask = max(leadMask, 1.0 - smoothstep(0.016, 0.036, abs(roseD - petal)));
        leadMask = max(leadMask, 1.0 - smoothstep(0.014, 0.032, abs(roseD - innerRose)));

        if (tier == 0) {
            // Tier 0 (Lower wide bays): Royal Sapphire & Emerald gothic arches with Ruby-Gold hearts
            if (roseD < innerRose)       glassCol = amberGold;
            else if (roseD < petal)      glassCol = (alt < 0.5) ? ruby : crimson;
            else if (cx + v < 1.0)       glassCol = (alt < 0.5) ? sapphire : emerald;
            else                         glassCol = turquoise;
            if (cx > 0.84 || v < 0.10)   glassCol = amberGold;
        } else if (tier == 1) {
            // Tier 1 (Hero mid dome — star of cam1 & cam4!): Radiant Rose-Window Medallions!
            if (roseD < innerRose)       glassCol = amberGold * 1.15;
            else if (roseD < petal)      glassCol = (mod(floor((ang + 3.14159) * 4.0 / 3.14159), 2.0) < 0.5) ? ruby : amethyst;
            else if (cx + v < 1.0)       glassCol = (alt < 0.5) ? turquoise : sapphire;
            else                         glassCol = (alt < 0.5) ? emerald : crimson;
            if (cx > 0.86)               glassCol = amberGold;
        } else if (tier == 2) {
            // Tier 2 (Upper jewel band): Amethyst, Ruby & Golden Sunburst petals
            if (roseD < innerRose)       glassCol = turquoise;
            else if (roseD < petal)      glassCol = amberGold;
            else if (cx + v < 1.0)       glassCol = (alt < 0.5) ? amethyst : ruby;
            else                         glassCol = sapphire;
        } else {
            // Tier 3 (Oculus Crown Collar): Alternating Golden & Sapphire Sunburst Crown
            float ray = step(0.5, fract(u * 2.0));
            glassCol = mix(amberGold, sapphire, ray);
            if (v > 0.72) glassCol = mix(glassCol, ruby, 0.65);
        }
    }

    // Authentic cathedral glass mottling & color brilliance
    glassCol *= (0.76 + 0.42 * glassWarp + 0.10 * fineRipple) * uVibrancy;

    vec3 N = normalize(vNormal);
    vec3 V = normalize(uEye - vWorld);
    if (dot(N, V) < 0.0) N = -N;
    vec3 L = normalize(uSun);

    // Subtle bumpy glass refraction normal perturbation for sparkling speculars
    vec3 pertN = normalize(N + vec3(fineRipple - 0.5, 0.0, glassWarp - 0.5) * 0.09);
    vec3 R = reflect(-V, pertN);
    vec3 T = normalize(-V + (pertN - N) * 0.14);

    vec3 skyRefl  = mix(textureLod(uSkyA, R, 1.2).rgb, textureLod(uSkyB, R, 1.2).rgb, uBlend);
    vec3 skyTrans = mix(textureLod(uSkyA, T, 0.5).rgb, textureLod(uSkyB, T, 0.5).rgb, uBlend);

    // Backlit sunlight & moonlight transmission + warm upward lantern bounce illuminating interior glass!
    float sunRadLen = length(uSunRadiance);
    float dayFactor = clamp(sunRadLen / 3.5, 0.0, 1.0);
    float forwardScatter = pow(max(dot(-V, L), 0.0), 3.0);
    vec3 transmittedSun = glassCol * uSunRadiance * (0.28 + 0.95 * forwardScatter);
    vec3 transmittedSky = glassCol * (skyTrans * 1.15 + uSkyAmbient * 0.85);

    // At twilight & night, warm courtyard lantern pools & fountain uplights bathe the glass from inside!
    vec3 warmInterior = glassCol * vec3(1.00, 0.68, 0.34) * (0.46 * uLampScale);

    // Subtle self-luminous jewel glow so stained glass stays richly vibrant at twilight & night
    vec3 nightJewel = glassCol * mix(0.18, 0.10, dayFactor);

    float fresnel = 0.04 + 0.96 * pow(1.0 - clamp(dot(pertN, V), 0.0, 1.0), 4.5);
    float spec = pow(max(dot(R, L), 0.0), 96.0) * 1.4;

    vec3 glassHdr = transmittedSun + transmittedSky + warmInterior + nightJewel
                  + skyRefl * fresnel * 0.65 + uSunRadiance * spec * 0.35;

    // Dark soldered metallic lead cames
    vec3 leadCol = vec3(0.035, 0.032, 0.030) * (0.4 + 0.6 * dayFactor)
                 + vec3(0.22, 0.16, 0.10) * (0.35 * uLampScale + spec * 0.4);

    vec3 finalHdr = mix(glassHdr, leadCol, leadMask);

    // Translucent glass alpha: rich stained-glass color in daylight/sunset, crystal-translucent at night so 2K stars glimmer through!
    float glassAlpha = mix(0.56, 0.72, dayFactor) + 0.10 * fresnel;
    float alpha = clamp(mix(glassAlpha, 0.95, leadMask), 0.0, 0.97);

    color = vec4(finalHdr, alpha);
    float lum = dot(finalHdr, vec3(0.299, 0.587, 0.114));
    bright = vec4(lum > uThreshold * 0.95 ? finalHdr * 0.55 : vec3(0.0), alpha);
}
