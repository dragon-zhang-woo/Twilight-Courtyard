#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

in vec3 vDir;
uniform samplerCube uSkybox;
uniform float uBloomThreshold;

void main() {
    vec3 env = texture(uSkybox, normalize(vDir)).rgb * 1.15;
    FragColor = vec4(env, 1.0);
    float b = dot(env, vec3(0.2126, 0.7152, 0.0722));
    BrightColor = (b > uBloomThreshold * 1.1) ? vec4(env * 0.65, 1.0) : vec4(0.0, 0.0, 0.0, 1.0);
}
