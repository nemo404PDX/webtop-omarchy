#version 450
layout(push_constant) uniform Push { uint frame_index; } pc;
layout(location=0) out vec4 color;
void main() {
    uint tile = uint(gl_FragCoord.x)/64u + uint(gl_FragCoord.y)/64u + pc.frame_index;
    color = (tile & 1u) != 0u ? vec4(1,0,0,1) : vec4(0,0,1,1);
}
