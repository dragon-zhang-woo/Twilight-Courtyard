#version 330 core
in vec3 world;
layout(location=0) out vec4 color;
layout(location=1) out vec4 bright;
uniform sampler2D uWaves, uShadow;
uniform samplerCube uSkyA, uSkyB;
uniform mat4 uLightVP;
uniform vec3 uEye, uSun, uRadiance;
uniform float uLampScale, uTime, uBlend, uStrength, uThreshold;
uniform int uShadows;
void main() {
    vec2 p = world.xz - vec2(0,2);
    float r = length(p);
    if (r > 1.32 || r < .495) discard;
    vec2 d = texture(uWaves,p*.87+vec2(.035,-.093)*uTime).rg;
    d += .62*texture(uWaves,p.yx*1.64+vec2(-.11,.041)*uTime).gr;
    d += .26*normalize(p)*sin(49.0*r-5.7*uTime);
    vec3 N = normalize(vec3(d.x*uStrength,1,d.y*uStrength));
    vec3 V = normalize(uEye-world);
    vec3 R = reflect(-V,N);
    vec3 sky = mix(textureLod(uSkyA,R,1.5).rgb,textureLod(uSkyB,R,1.5).rgb,uBlend);
    float fresnel = .02+.98*pow(1.-clamp(dot(N,V),0.,1.),5.);
    vec3 uvz = (uLightVP*vec4(world,1)).xyz*.5+.5;
    float sun = uShadows == 0 ? 1.0 : step(uvz.z-.0005,texture(uShadow,uvz.xy).r);
    float glint = pow(max(dot(R,uSun),0.),190.) * 2.0;
    vec3 body = vec3(.016,.073,.083)*(.18+.25*length(uRadiance));
    vec3 hdr = mix(body,sky,fresnel)+sun*uRadiance*glint;
    // Two warm basin lights appear as broken highlights in the ripples.
    for (int j=0;j<2;++j) {
        vec3 L = normalize(vec3(j==0 ? -1.58 : 1.58,.85,2)-world);
        hdr += vec3(1,.48,.16)*pow(max(dot(R,L),0.),96.)*uLampScale;
    }
    color = vec4(hdr,.89);
    bright = vec4(dot(hdr,vec3(.299,.587,.114))>uThreshold ? hdr : vec3(0),.89);
}
