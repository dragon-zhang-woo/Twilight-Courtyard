#version 330 core
in vec2 vUV;
out vec2 shafts;
uniform sampler2D uPosition, uShadow;
uniform mat4 uLightVP;
uniform vec3 uEye, uSun;

void main() {
    vec4 surface = texture(uPosition, vUV);
    if (surface.a < 0.5) { shafts = vec2(0.0); return; }
    vec3 delta = surface.xyz - uEye;
    float distanceToSurface = max(length(delta), 0.001);
    vec3 ray = delta / distanceToSurface;
    // Clip each ray to opaque geometry. Directional shadows use an orthographic projection.
    const int steps = 24;
    float stepSize = min(distanceToSurface, 32.0) / float(steps);
    vec3 start = (uLightVP * vec4(uEye,1)).xyz * 0.5 + 0.5;
    vec3 stride = (uLightVP * vec4(ray * stepSize,0)).xyz * 0.5;
    float phase = fract(52.982 * fract(dot(gl_FragCoord.xy, vec2(0.06711056,0.00583715))));
    float visible = 0.0;
    for (int i=0; i<steps; ++i) {
        float s = float(i)+phase;
        vec3 p = start + stride*s;
        float y = uEye.y + s*stepSize*ray.y;
        if (any(lessThan(p,vec3(0))) || any(greaterThan(p,vec3(1)))) continue;
        float lit = step(p.z, textureLod(uShadow,p.xy,0.0).r);
        visible += lit * (1.0-smoothstep(3.5,6.5,y)) * exp(-0.048*s*stepSize);
    }
    float mu = max(dot(ray,uSun),0.0);
    shafts = vec2(visible*stepSize*(0.32 + 1.3*mu*mu*mu),distanceToSurface);
}
