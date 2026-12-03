#version 450
layout(location = 0) in vec2 texcoord;
layout(location = 1) in vec4 tint;
layout(location = 0) out vec4 color;
layout(set = 0, binding = 0) uniform sampler2D image;
layout(push_constant) uniform Draw { vec2 scale; int atlas; } draw;
void main() {
    vec4 pixel = texture(image, texcoord);
    color = tint * (draw.atlas != 0 ? vec4(1.0, 1.0, 1.0, pixel.r) : pixel);
}
