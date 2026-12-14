#version 440

layout(location = 0) in vec3 tint;
layout(location = 0) out vec4 fragment;

void main() {
    const float alpha = 0.75;
    fragment = vec4(tint * alpha, alpha);
}
