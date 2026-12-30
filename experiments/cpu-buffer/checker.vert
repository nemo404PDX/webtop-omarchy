#version 450
void main() {
    // Fullscreen triangle; no vertex buffer needed.
    vec2 xy[3] = vec2[](vec2(-1,-1), vec2(3,-1), vec2(-1,3));
    gl_Position = vec4(xy[gl_VertexIndex], 0, 1);
}
