#version 330 core
uniform mat4 uVP;
out vec3 world;
void main() {
    // Shallow layer above the baked pool (y=.56), below its stone lip (y=.58).
    const vec2 corners[4] = vec2[4](vec2(-1,-1),vec2(-1,1),vec2(1,-1),vec2(1,1));
    world = vec3(0,.572,2) + vec3(corners[gl_VertexID].x,0,corners[gl_VertexID].y)*1.32;
    gl_Position = uVP * vec4(world,1);
}
