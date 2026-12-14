#version 330 core
uniform mat4 view, projection;
uniform vec3 center, halfSize;
uniform float seconds, radius;
uniform bool snow;
out vec2 uv;
out float strength;
float random01(uint n) {
    n ^= n >> 16u;
    n *= 0x7feb352du;
    n ^= n >> 15u;
    return float(n & 65535u)/65536.0;
}
void main() {
    uint id=uint(gl_InstanceID)*4u;
    vec3 seed=vec3(random01(id+1u),random01(id+2u),random01(id+3u));
    float phase=6.283185*seed.z;
    vec3 offset;
    if (snow) {
        float age=fract(seed.y+seconds*mix(.12,.30,seed.z));
        offset=vec3(.88*(2.*seed.x-1.)+.12*sin(phase+age*4.),
                    1.-2.*age,2.*seed.z-1.);
        strength=smoothstep(0.,.08,age)*(1.-smoothstep(.9,1.,age));
    } else {
        offset=.78*(2.*seed-1.)+.2*vec3(sin(seconds*.8+phase),
            cos(seconds*1.2+seed.x*6.28),sin(seconds*.64+seed.y*6.28));
        strength=.35+.65*pow(.5+.5*sin(seconds*2.4+phase),2.);
    }
    uv=vec2(gl_VertexID%2,gl_VertexID/2)*2.-1.;
    vec4 eye=view*vec4(center+halfSize*offset,1);
    eye.xy+=uv*radius*mix(.7,1.3,seed.x);
    gl_Position=projection*eye;
}
