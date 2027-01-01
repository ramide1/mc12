#version 450

layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in float a_shade;
layout(location = 3) in vec4 a_color;

layout(push_constant) uniform PushConstants {
    mat4 mvp;
    int has_tex;
} pc;

layout(location = 0) out vec2 v_uv;
layout(location = 1) out float v_shade;
layout(location = 2) out vec4 v_color;
layout(location = 3) flat out int v_has_tex;

void main() {
    v_uv = a_uv;
    v_shade = a_shade;
    v_color = a_color;
    v_has_tex = pc.has_tex;
    gl_Position = pc.mvp * vec4(a_pos, 1.0);
}
