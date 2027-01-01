#version 450

layout(location = 0) in vec2 v_uv;
layout(location = 1) in float v_shade;
layout(location = 2) in vec4 v_color;
layout(location = 3) flat in int v_has_tex;

layout(binding = 0) uniform sampler2D u_tex;

layout(location = 0) out vec4 o_color;

void main() {
    vec4 base = (v_has_tex != 0) ? texture(u_tex, v_uv) : vec4(1.0);
    float out_a = base.a * v_color.a;
    if (out_a < 0.1) discard;
    o_color = vec4(base.rgb * v_shade * v_color.rgb, out_a);
}
