#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;

uniform sampler2D uEarthDay;
uniform sampler2D uEarthSpec;
uniform sampler2D uEarthClouds;
uniform sampler2D uEarthNight;

uniform vec3 uViewPos;
uniform vec3 uSunDir;          // direction TOWARD sun
uniform vec3 uAtmoColor;       // sapphire-cyan Rayleigh glow
uniform vec3 uTerminatorTint;  // warm sunset/amber terminator scatter
uniform float uCloudOffset;
uniform float uNightBoost;
uniform float uBloomThreshold;

void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uViewPos - vWorldPos);
    vec3 L = normalize(uSunDir);

    float ndotl = dot(N, L);
    // Smooth day/twilight/night blend across terminator
    float dayFactor = smoothstep(-0.18, 0.30, ndotl);
    float twilight  = exp(-pow((ndotl + 0.03) / 0.16, 2.0));

    vec3 dayAlb = texture(uEarthDay, vUV).rgb;
    float oceanMask = texture(uEarthSpec, vUV).r;

    // Independent drifting cloud layer (NASA earth_clouds_1024.png stores cloud opacity in alpha!)
    vec2 cloudUV = vec2(fract(vUV.x + uCloudOffset), vUV.y);
    vec2 shadowUV = vec2(fract(vUV.x + uCloudOffset - 0.004), clamp(vUV.y + 0.002, 0.0, 1.0));
    vec4 cloudSample = texture(uEarthClouds, cloudUV);
    float cloud = cloudSample.a;
    float cloudShadow = texture(uEarthClouds, shadowUV).a;

    // Warm golden-amber sunlit clouds + sunlit ocean glint
    vec3 H = normalize(L + V);
    float oceanSpec = pow(max(dot(N, H), 0.0), 36.0) * oceanMask * (1.0 - cloud * 0.85) * 0.75;

    // Slightly enrich warm continental ochre & deep oceanic sapphire like the iconic reference
    vec3 richEarth = mix(dayAlb, dayAlb * vec3(1.18, 0.94, 0.74), 1.0 - oceanMask);
    vec3 surfaceDay = richEarth * (1.0 - cloudShadow * 0.42) * (0.08 + 1.08 * max(ndotl, 0.0)) +
                      vec3(0.75, 0.90, 1.0) * oceanSpec;
    surfaceDay += uTerminatorTint * twilight * (0.24 + 0.35 * cloud);

    // Blend drifting clouds over surface
    vec3 cloudLit = vec3(0.95, 0.91, 0.86) * (0.10 + 1.05 * max(ndotl, 0.0)) + uTerminatorTint * twilight * 0.55;
    vec3 litEarth = mix(surfaceDay, cloudLit, clamp(cloud * 0.86, 0.0, 1.0));

    // Night hemisphere: deep space-blue shadow + glowing golden city lights
    vec3 nightBase = richEarth * vec3(0.025, 0.045, 0.095);
    vec3 cityLights = texture(uEarthNight, vUV).rgb * uNightBoost * (1.0 - cloud * 0.65);
    vec3 nightSide = nightBase + cityLights * (1.0 - dayFactor);

    vec3 color = mix(nightSide, litEarth, dayFactor);

    // Iconic Rayleigh Atmospheric Limb Glow (electric sapphire-cyan crescent wrapping Earth's edge!)
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.1);
    float limbSun = 0.42 + 0.95 * smoothstep(-0.35, 0.55, ndotl);
    vec3 atmoRim = uAtmoColor * fresnel * limbSun * 1.95;
    color += atmoRim;

    // Subtle cinematic upper-pole atmospheric vignette so the bottom crescent glows brightest behind David & Lucy
    float verticalMood = smoothstep(0.08, 0.52, vUV.y);
    color *= (0.42 + 0.58 * verticalMood);

    FragColor = vec4(color, 1.0);
    float b = dot(color, vec3(0.2126, 0.7152, 0.0722));
    BrightColor = (b > uBloomThreshold * 0.85) ? vec4(color * 0.85, 1.0) : vec4(0.0, 0.0, 0.0, 1.0);
}
