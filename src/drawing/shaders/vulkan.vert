#version 450
layout(location = 0) in vec2 xy;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec4 color;
layout(location = 0) out vec2 texcoord;
layout(location = 1) out vec4 tint;
layout(push_constant) uniform Draw { vec2 scale; int atlas; } draw;
void main() {
    gl_Position = vec4(xy * draw.scale - vec2(1.0), 0.0, 1.0);
    texcoord = uv;
    tint = color;
}
