#version 330 core
uniform bool snow;
in vec2 uv;
in float strength;
layout(location=0) out vec4 color;
layout(location=1) out vec4 bright;
uniform float threshold;
void main() {
    float r=length(uv);
    float glow=1.-smoothstep(.05,1.,r);
    vec3 tint=snow ? vec3(.65,.8,1.) : mix(vec3(.6,1.,.13),vec3(2.,2.,.8),glow);
    float alpha=strength*glow*glow;
    color=vec4(tint,alpha);
    float luminance=dot(tint,vec3(.2126,.7152,.0722));
    bright=vec4(luminance>threshold ? tint : vec3(0.),alpha);
}
