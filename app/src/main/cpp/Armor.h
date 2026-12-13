#pragma once

#include "TextureLoader.h"
#include "GameTypes.h"
#include <vector>

namespace psx {

// The UV islands are shared by every joint. Bake one atlas at startup so
// etching, rolled borders, hand-brushed steel and links cost one texture read.
inline Texture2D forgeArmor() {
    constexpr int size = 512;
    std::vector<uint8_t> pixels(size * size * 4);
    uint32_t seed = 77831;
    auto noise = [&]() {
        seed = seed * 1664525u + 1013904223u;
        return float(seed >> 8) / 16777216.f - 0.5f;
    };
    for (int y = 0; y < size; ++y) {
        const float brush = noise() * 0.046f;
        for (int x = 0; x < size; ++x) {
            float u = (x + .5f) / size, v = (y + .5f) / size;
            const float grain = brush + noise() * .088f;
            Vec3 c;
            if (v >= .5f) {
                float t = (v - .52f) / .46f;
                const float flute = std::cos(12 * kTwoPi * (u + .012f * std::sin(t * kPi)));
                const float sheen = .52f + flute * .06f + .14f * t + .08f * std::sin(44*u + 3*t);
                c = Vec3{.68f,.82f,1.f} * (sheen + grain);
                const float edge = std::min(t,1-t);
                const float scroll = std::fabs(edge - .106f - .026f * std::sin(24 * kTwoPi * u));
                if (edge < .045f || scroll < .006f) c = Vec3{1,.71f,.33f} * (.85f + grain + .12f*flute);
                if (std::fabs(edge-.053f) < .009f) c *= .35f;
            } else if (u < .5f) {
                const float row = v * 58;
                const float rx = u * 42 + .5f * std::floor(row);
                float d = std::hypot((rx-std::floor(rx)-.5f)*1.8f,(row-std::floor(row)-.5f)*2);
                c = Vec3{.7f,.81f,.92f} * (.10f + .37f * smoothstepf(.22f,.7f,d) *
                    (1-smoothstepf(.74f,.98f,d)) + grain);
            } else {
                const float scale = (v-.02f) / .46f * 4;
                const float t = scale - std::floor(scale);
                c = Vec3{.61f,.76f,.96f} * (.36f + .32f*t + grain);
                if (t > .87f) c = Vec3{.85f,.59f,.28f} * (.93f + grain);
                if (t < .09f) c *= .36f;
            }
            const size_t p = (y*size+x)*4;
            pixels[p] = uint8_t(clampf(c.x,0,1)*255);
            pixels[p+1] = uint8_t(clampf(c.y,0,1)*255);
            pixels[p+2] = uint8_t(clampf(c.z,0,1)*255);
            pixels[p+3] = 255;
        }
    }
    return TextureLoader::createFromRgba(pixels.data(),size,size,TextureWrap::ClampToEdge);
}
} // namespace psx
