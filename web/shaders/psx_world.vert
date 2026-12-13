#version 300 es
precision highp float;

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;
layout(location = 3) in vec4 aColor;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
uniform float uVertexSnap;
uniform vec2 uSnapGrid;
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform vec3 uAmbientColor;

out vec2 vUv;
out vec2 vUvAffine;
out float vClipW;
out vec3 vWorldPos;
out vec3 vWorldNormal;
out vec3 vGouraudLight;
out vec4 vVertexColor;
out float vViewDist;

void main() {
    vec4 worldPos4 = uModel * vec4(aPos, 1.0);
    vec4 viewPos = uView * worldPos4;
    vec4 clipPos = uProj * viewPos;

    if (uVertexSnap > 0.5 && clipPos.w > 0.0001) {
        vec2 halfGrid = max(uSnapGrid, vec2(1.0)) * 0.5;
        vec2 ndc = clipPos.xy / clipPos.w;
        vec2 snapped = floor(ndc * halfGrid + 0.5) / halfGrid;
        ndc = mix(ndc, snapped, 0.18);
        clipPos.xy = ndc * clipPos.w;
    }

    mat3 normalMat = mat3(uModel);
    vec3 worldN = normalize(normalMat * aNormal);
    vec3 L = normalize(uLightDir);

    // PS1 Gouraud directional + hemisphere sky-to-stone ambient fill
    float ndotl = max(dot(worldN, L), 0.0);
    float wrapDiffuse = max(dot(worldN, L) * 0.65 + 0.35, 0.0);
    float hemi = worldN.y * 0.5 + 0.5;
    vec3 hemiAmbient = mix(uAmbientColor * 0.72, uAmbientColor * 1.18, hemi);

    vGouraudLight = hemiAmbient + uLightColor * (ndotl * 0.78 + wrapDiffuse * 0.14);
    vWorldPos = worldPos4.xyz;
    vWorldNormal = worldN;
    vVertexColor = aColor;
    vViewDist = length(viewPos.xyz);

    vUv = aUv;
    vClipW = clipPos.w;
    vUvAffine = aUv * clipPos.w;

    gl_Position = clipPos;
}
