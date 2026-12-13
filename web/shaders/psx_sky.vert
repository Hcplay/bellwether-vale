#version 300 es
precision highp float;

layout(location = 0) in vec3 aPos;
layout(location = 2) in vec2 aUv;

uniform mat4 uView;
uniform mat4 uProj;

out vec3 vDir;
out vec2 vUv;

void main() {
    mat4 rotView = mat4(mat3(uView));
    vec4 clipPos = uProj * rotView * vec4(aPos, 1.0);
    vDir = aPos;
    vUv = aUv;
    gl_Position = clipPos;
}
