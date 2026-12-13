#version 300 es
precision highp float;

in vec2 vUv;

uniform sampler2D uSceneTex;
uniform vec2 uFboSize;
uniform float uDitherEnabled;
uniform float uDamageFlash;
uniform float uParryFlash;

out vec4 fragColor;

const float kBayer8x8[64] = float[64](
     0.0/64.0, 32.0/64.0,  8.0/64.0, 40.0/64.0,  2.0/64.0, 34.0/64.0, 10.0/64.0, 42.0/64.0,
    48.0/64.0, 16.0/64.0, 56.0/64.0, 24.0/64.0, 50.0/64.0, 18.0/64.0, 58.0/64.0, 26.0/64.0,
    12.0/64.0, 44.0/64.0,  4.0/64.0, 36.0/64.0, 14.0/64.0, 46.0/64.0,  6.0/64.0, 38.0/64.0,
    60.0/64.0, 28.0/64.0, 52.0/64.0, 20.0/64.0, 62.0/64.0, 30.0/64.0, 54.0/64.0, 22.0/64.0,
     3.0/64.0, 35.0/64.0, 11.0/64.0, 43.0/64.0,  1.0/64.0, 33.0/64.0,  9.0/64.0, 41.0/64.0,
    51.0/64.0, 19.0/64.0, 59.0/64.0, 27.0/64.0, 49.0/64.0, 17.0/64.0, 57.0/64.0, 25.0/64.0,
    15.0/64.0, 47.0/64.0,  7.0/64.0, 39.0/64.0, 13.0/64.0, 45.0/64.0,  5.0/64.0, 37.0/64.0,
    63.0/64.0, 31.0/64.0, 55.0/64.0, 23.0/64.0, 61.0/64.0, 29.0/64.0, 53.0/64.0, 21.0/64.0
);

void main() {
    vec3 col = texture(uSceneTex, vUv).rgb;
    // Gentle S-curve deepens shadow troughs without losing retro dark-fantasy detail
    col = mix(col, col * col * (3.0 - 2.0 * col), 0.14);

    if (uDitherEnabled > 0.5) {
        ivec2 px = ivec2(floor(vUv * uFboSize)) & 7;
        float threshold = kBayer8x8[px.y * 8 + px.x];
        col = clamp(floor(col * 31.0 + 0.5 + (threshold - 0.5) * 1.16) / 31.0, 0.0, 1.0);
    }

    vec2 centered = (vUv - 0.5) * 2.0;
    float radial = length(centered);

    if (uDamageFlash > 0.001) {
        float vignette = smoothstep(0.25, 1.35, radial);
        float pulse = clamp(uDamageFlash, 0.0, 1.0) * (0.35 + 0.65 * vignette);
        col = mix(col, vec3(0.86, 0.06, 0.04), pulse * 0.72);
    }

    if (uParryFlash > 0.001) {
        float burst = clamp(1.0 - radial * 0.45, 0.25, 1.0);
        float p = clamp(uParryFlash, 0.0, 1.0) * burst;
        col = clamp(col + vec3(0.55, 0.88, 0.62) * (p * 0.55), 0.0, 1.0);
    }

    float vignette = smoothstep(.61,1.5,radial);
    fragColor = vec4(col*(1.0-.205*vignette),1.0);
}
