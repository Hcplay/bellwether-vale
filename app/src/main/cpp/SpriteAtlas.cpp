#include "SpriteAtlas.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace psx {

namespace {

constexpr int kCell = SpriteAtlas::kCellSize;

enum MatId : uint8_t {
    MAT_NONE = 0,
    MAT_STEEL,
    MAT_DARK_IRON,
    MAT_BRASS,
    MAT_CRIMSON,
    MAT_BONE,
    MAT_SHROUD,
    MAT_WOOD,
    MAT_EMERALD_ROBE,
    MAT_VIOLET_ROBE,
    MAT_TEAL_VESTMENT,
    MAT_MASK_DARK,
    MAT_BLADE_STEEL,
    MAT_PILGRIM_CLOAK,
    MAT_SPIRIT_CLOTH,
    MAT_GLOW_EMBER,
    MAT_GLOW_SWAMP,
    MAT_GLOW_ARCANE,
    MAT_GLOW_BLOOD,
    MAT_GLOW_GOLD,
    MAT_GLOW_SPIRIT,
    MAT_SLASH_SILVER,
    MAT_SLASH_GOLD,
    MAT_COUNT
};

enum PixelFlag : uint8_t {
    FLAG_NONE = 0,
    FLAG_EMISSIVE = 1 << 0,
    FLAG_NO_OUTLINE = 1 << 1
};

struct Rgb8 {
    uint8_t r, g, b;
};

using Ramp5 = std::array<Rgb8, 5>;

constexpr std::array<Ramp5, MAT_COUNT> kRamps = {{
    {{ {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} }},
    // MAT_STEEL (dark gunmetal plate with bright ridge)
    {{ {22,25,35}, {44,50,68}, {80,92,118}, {132,148,176}, {208,224,246} }},
    // MAT_DARK_IRON (charcoal iron mail & greaves)
    {{ {15,16,22}, {28,31,42}, {48,54,70}, {78,86,108}, {122,134,158} }},
    // MAT_BRASS (antique tarnished gold)
    {{ {48,28,12}, {96,60,22}, {162,110,40}, {218,162,66}, {252,226,138} }},
    // MAT_CRIMSON (deep royal velvet crimson)
    {{ {32,8,14}, {72,14,26}, {122,24,38}, {172,42,54}, {214,82,88} }},
    // MAT_BONE (aged ivory skeleton)
    {{ {48,40,34}, {98,84,68}, {154,136,110}, {202,184,152}, {234,222,194} }},
    // MAT_SHROUD (grave moss-ash rags)
    {{ {20,24,22}, {38,46,40}, {64,76,66}, {98,112,94}, {136,148,128} }},
    // MAT_WOOD (dark weathered oak)
    {{ {24,16,12}, {50,34,22}, {84,56,36}, {120,82,54}, {154,114,78} }},
    // MAT_EMERALD_ROBE (swamp moss layered robes)
    {{ {14,24,18}, {26,50,34}, {44,86,56}, {72,126,82}, {116,168,118} }},
    // MAT_VIOLET_ROBE (astral midnight-amethyst)
    {{ {18,12,32}, {38,24,68}, {68,42,116}, {112,72,172}, {164,126,220} }},
    // MAT_TEAL_VESTMENT (Cantor midnight-teal)
    {{ {10,20,26}, {20,42,54}, {34,74,92}, {58,118,138}, {98,164,180} }},
    // MAT_MASK_DARK (deep obsidian / iron mask)
    {{ {10,11,16}, {18,20,28}, {32,36,48}, {52,58,74}, {82,90,110} }},
    // MAT_BLADE_STEEL (forged broadsword/greatsword)
    {{ {34,38,48}, {68,78,96}, {122,136,158}, {188,204,228}, {244,248,255} }},
    // MAT_PILGRIM_CLOAK (weathered ash-umber cloak)
    {{ {24,20,18}, {48,40,36}, {78,66,58}, {114,98,86}, {152,134,118} }},
    // MAT_SPIRIT_CLOTH (pale spectral teal-silver)
    {{ {24,52,60}, {44,96,106}, {76,148,158}, {124,200,208}, {188,238,242} }},
    // MAT_GLOW_EMBER
    {{ {140,42,10}, {210,82,18}, {255,142,38}, {255,204,96}, {255,244,196} }},
    // MAT_GLOW_SWAMP
    {{ {20,96,36}, {44,166,66}, {94,226,104}, {168,255,156}, {232,255,220} }},
    // MAT_GLOW_ARCANE
    {{ {92,26,152}, {150,56,226}, {198,114,255}, {232,184,255}, {255,240,255} }},
    // MAT_GLOW_BLOOD
    {{ {116,12,30}, {188,26,54}, {240,60,84}, {255,134,144}, {255,214,218} }},
    // MAT_GLOW_GOLD
    {{ {126,80,18}, {192,132,34}, {244,188,66}, {255,226,128}, {255,250,210} }},
    // MAT_GLOW_SPIRIT
    {{ {24,88,98}, {52,156,166}, {102,216,222}, {176,244,246}, {234,255,255} }},
    // MAT_SLASH_SILVER
    {{ {92,110,136}, {148,174,206}, {204,228,250}, {238,248,255}, {255,255,255} }},
    // MAT_SLASH_GOLD
    {{ {148,92,26}, {212,144,48}, {255,200,90}, {255,236,160}, {255,252,226} }}
}};

struct CanvasPixel {
    uint8_t mat = MAT_NONE;
    uint8_t flags = FLAG_NONE;
    float depth = -1000.0f;
    float nx = 0.0f;
    float ny = 0.0f;
    float nz = 1.0f;
};

class PixelCanvas {
public:
    PixelCanvas() : buf_(kCell * kCell) {}

    void clear() {
        std::fill(buf_.begin(), buf_.end(), CanvasPixel{});
    }

    void plot(int x, int y, float depth, float nx, float ny, float nz, uint8_t mat, uint8_t flags = FLAG_NONE) {
        if (x < 1 || x >= kCell - 1 || y < 1 || y >= kCell - 1 || mat == MAT_NONE) return;
        CanvasPixel& dst = buf_[y * kCell + x];
        if (depth >= dst.depth) {
            dst.mat = mat;
            dst.flags = flags;
            dst.depth = depth;
            const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
            if (len > 1e-4f) {
                dst.nx = nx / len;
                dst.ny = ny / len;
                dst.nz = nz / len;
            } else {
                dst.nx = 0.0f;
                dst.ny = 0.0f;
                dst.nz = 1.0f;
            }
        }
    }

    void drawEllipsoid(float cx, float cy, float rx, float ry, float cz, float rz,
                       uint8_t mat, uint8_t flags = FLAG_NONE) {
        const int x0 = std::max(1, static_cast<int>(std::floor(cx - rx - 1.0f)));
        const int x1 = std::min(kCell - 2, static_cast<int>(std::ceil(cx + rx + 1.0f)));
        const int y0 = std::max(1, static_cast<int>(std::floor(cy - ry - 1.0f)));
        const int y1 = std::min(kCell - 2, static_cast<int>(std::ceil(cy + ry + 1.0f)));
        const float irx = 1.0f / std::max(rx, 0.25f);
        const float iry = 1.0f / std::max(ry, 0.25f);
        for (int y = y0; y <= y1; ++y) {
            const float dy = ((y + 0.5f) - cy) * iry;
            for (int x = x0; x <= x1; ++x) {
                const float dx = ((x + 0.5f) - cx) * irx;
                const float d2 = dx * dx + dy * dy;
                if (d2 <= 1.0f) {
                    const float dz = std::sqrt(std::max(0.0f, 1.0f - d2));
                    plot(x, y, cz + dz * rz, dx, -dy, dz, mat, flags);
                }
            }
        }
    }

    void drawCapsule(float x0, float y0, float r0, float z0,
                     float x1, float y1, float r1, float z1,
                     uint8_t mat, uint8_t flags = FLAG_NONE) {
        const float maxR = std::max(r0, r1);
        const int bx0 = std::max(1, static_cast<int>(std::floor(std::min(x0, x1) - maxR - 1.0f)));
        const int bx1 = std::min(kCell - 2, static_cast<int>(std::ceil(std::max(x0, x1) + maxR + 1.0f)));
        const int by0 = std::max(1, static_cast<int>(std::floor(std::min(y0, y1) - maxR - 1.0f)));
        const int by1 = std::min(kCell - 2, static_cast<int>(std::ceil(std::max(y0, y1) + maxR + 1.0f)));
        const float vx = x1 - x0;
        const float vy = y1 - y0;
        const float len2 = std::max(vx * vx + vy * vy, 1e-4f);
        for (int y = by0; y <= by1; ++y) {
            for (int x = bx0; x <= bx1; ++x) {
                const float px = (x + 0.5f) - x0;
                const float py = (y + 0.5f) - y0;
                const float t = clampf((px * vx + py * vy) / len2, 0.0f, 1.0f);
                const float cx = x0 + vx * t;
                const float cy = y0 + vy * t;
                const float r = lerpf(r0, r1, t);
                const float dx = (x + 0.5f) - cx;
                const float dy = (y + 0.5f) - cy;
                const float d2 = dx * dx + dy * dy;
                if (d2 <= r * r) {
                    const float nz = std::sqrt(std::max(0.0f, 1.0f - d2 / std::max(r * r, 0.05f)));
                    const float z = lerpf(z0, z1, t) + nz * r;
                    plot(x, y, z, dx / std::max(r, 0.3f), -dy / std::max(r, 0.3f), nz, mat, flags);
                }
            }
        }
    }

    void drawPlate(float xTop, float yTop, float hwTop, float zTop,
                   float xBot, float yBot, float hwBot, float zBot,
                   uint8_t mat, float curveZ = 1.4f, uint8_t flags = FLAG_NONE) {
        const int y0 = std::max(1, static_cast<int>(std::floor(std::min(yTop, yBot))));
        const int y1 = std::min(kCell - 2, static_cast<int>(std::ceil(std::max(yTop, yBot))));
        const float spanY = std::max(1.0f, yBot - yTop);
        for (int y = y0; y <= y1; ++y) {
            const float v = clampf((y + 0.5f - yTop) / spanY, 0.0f, 1.0f);
            const float cx = lerpf(xTop, xBot, v);
            const float hw = lerpf(hwTop, hwBot, v);
            const int x0 = std::max(1, static_cast<int>(std::floor(cx - hw)));
            const int x1 = std::min(kCell - 2, static_cast<int>(std::ceil(cx + hw)));
            for (int x = x0; x <= x1; ++x) {
                const float u = ((x + 0.5f) - cx) / std::max(hw, 0.4f);
                if (std::fabs(u) > 1.0f) continue;
                const float bulge = std::sqrt(std::max(0.0f, 1.0f - u * u));
                const float z = lerpf(zTop, zBot, v) + bulge * curveZ;
                plot(x, y, z, u * 0.72f, (0.35f - v) * 0.35f, 0.6f + 0.4f * bulge, mat, flags);
            }
        }
    }

    void drawBlade(float x0, float y0, float z0, float x1, float y1, float z1,
                   float w0, float w1, uint8_t mat, uint8_t flags = FLAG_NONE) {
        const float vx = x1 - x0;
        const float vy = y1 - y0;
        const float len = std::sqrt(vx * vx + vy * vy);
        if (len < 0.2f) return;
        const float tx = vx / len;
        const float ty = vy / len;
        const float px = -ty;
        const float py = tx;
        const float maxW = std::max(w0, w1);
        const int bx0 = std::max(1, static_cast<int>(std::floor(std::min(x0, x1) - maxW - 1.0f)));
        const int bx1 = std::min(kCell - 2, static_cast<int>(std::ceil(std::max(x0, x1) + maxW + 1.0f)));
        const int by0 = std::max(1, static_cast<int>(std::floor(std::min(y0, y1) - maxW - 1.0f)));
        const int by1 = std::min(kCell - 2, static_cast<int>(std::ceil(std::max(y0, y1) + maxW + 1.0f)));
        for (int y = by0; y <= by1; ++y) {
            for (int x = bx0; x <= bx1; ++x) {
                const float dx = (x + 0.5f) - x0;
                const float dy = (y + 0.5f) - y0;
                const float along = dx * tx + dy * ty;
                if (along < -0.2f || along > len + 0.2f) continue;
                const float t = clampf(along / len, 0.0f, 1.0f);
                const float hw = lerpf(w0, w1, t);
                const float side = dx * px + dy * py;
                if (std::fabs(side) <= hw) {
                    const float edge = side / std::max(hw, 0.2f);
                    const float ridge = 1.0f - std::fabs(edge);
                    plot(x, y, lerpf(z0, z1, t) + ridge * 0.9f, px * edge * 0.8f, -py * edge * 0.8f, 0.65f + ridge * 0.35f, mat, flags);
                }
            }
        }
    }

    void drawRibbon(float xTop, float yTop, float hwTop, float zTop,
                    float xBot, float yBot, float hwBot, float zBot,
                    uint8_t mat, float waveAmp, float wavePhase,
                    bool tattered = true, int pleats = 4, uint8_t flags = FLAG_NONE) {
        const int y0 = std::max(1, static_cast<int>(std::floor(std::min(yTop, yBot))));
        const int y1 = std::min(kCell - 2, static_cast<int>(std::ceil(std::max(yTop, yBot))));
        const float spanY = std::max(1.0f, yBot - yTop);
        for (int y = y0; y <= y1; ++y) {
            const float v = clampf((y + 0.5f - yTop) / spanY, 0.0f, 1.0f);
            const float flutter = std::sin(v * 4.5f - wavePhase) * waveAmp * v;
            const float cx = lerpf(xTop, xBot, v) + flutter;
            const float hw = lerpf(hwTop, hwBot, v);
            const int x0 = std::max(1, static_cast<int>(std::floor(cx - hw)));
            const int x1 = std::min(kCell - 2, static_cast<int>(std::ceil(cx + hw)));
            for (int x = x0; x <= x1; ++x) {
                const float u = ((x + 0.5f) - cx) / std::max(hw, 0.5f);
                if (std::fabs(u) > 1.0f) continue;
                if (tattered && v > 0.78f) {
                    const float notch = 0.81f + 0.19f * std::fabs(std::sin(u * 9.5f + wavePhase * 0.25f));
                    if (v > notch) continue;
                }
                const float fold = std::sin(u * pleats * kPi + wavePhase * 0.28f * v);
                const float z = lerpf(zTop, zBot, v) + fold * 0.40f;
                const float nx = u * 0.42f + std::cos(u * pleats * kPi) * 0.28f;
                plot(x, y, z, nx, -0.10f + 0.20f * v, 0.88f, mat, flags);
            }
        }
    }

    void drawTriangle(float x0, float y0, float z0,
                      float x1, float y1, float z1,
                      float x2, float y2, float z2,
                      uint8_t mat, uint8_t flags = FLAG_NONE) {
        const int minX = std::max(1, static_cast<int>(std::floor(std::min({x0, x1, x2}))));
        const int maxX = std::min(kCell - 2, static_cast<int>(std::ceil(std::max({x0, x1, x2}))));
        const int minY = std::max(1, static_cast<int>(std::floor(std::min({y0, y1, y2}))));
        const int maxY = std::min(kCell - 2, static_cast<int>(std::ceil(std::max({y0, y1, y2}))));
        auto edge = [](float ax, float ay, float bx, float by, float px, float py) {
            return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
        };
        const float area = edge(x0, y0, x1, y1, x2, y2);
        if (std::fabs(area) < 0.05f) return;
        const float invA = 1.0f / area;
        for (int y = minY; y <= maxY; ++y) {
            for (int x = minX; x <= maxX; ++x) {
                const float px = x + 0.5f;
                const float py = y + 0.5f;
                const float w0 = edge(x1, y1, x2, y2, px, py) * invA;
                const float w1 = edge(x2, y2, x0, y0, px, py) * invA;
                const float w2 = edge(x0, y0, x1, y1, px, py) * invA;
                if (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f) {
                    const float z = w0 * z0 + w1 * z1 + w2 * z2;
                    plot(x, y, z, (w1 - w2) * 0.4f, -0.2f, 0.9f, mat, flags);
                }
            }
        }
    }

    void drawCrescentSlash(float cx, float cy, float rOuter, float rInner,
                           float startDeg, float endDeg, float z,
                           uint8_t mat, uint8_t flags = FLAG_EMISSIVE | FLAG_NO_OUTLINE) {
        const float a0 = startDeg * kDegToRad;
        const float a1 = endDeg * kDegToRad;
        const int minX = std::max(1, static_cast<int>(std::floor(cx - rOuter - 1.0f)));
        const int maxX = std::min(kCell - 2, static_cast<int>(std::ceil(cx + rOuter + 1.0f)));
        const int minY = std::max(1, static_cast<int>(std::floor(cy - rOuter - 1.0f)));
        const int maxY = std::min(kCell - 2, static_cast<int>(std::ceil(cy + rOuter + 1.0f)));
        for (int y = minY; y <= maxY; ++y) {
            for (int x = minX; x <= maxX; ++x) {
                const float dx = (x + 0.5f) - cx;
                const float dy = (y + 0.5f) - cy;
                const float r = std::hypot(dx, dy);
                if (r > rOuter || r < rInner) continue;
                float ang = std::atan2(dy, dx);
                float span = a1 - a0;
                float rel = ang - a0;
                while (rel < -kPi) rel += kTwoPi;
                while (rel > kPi) rel -= kTwoPi;
                if (span < 0.0f) {
                    rel = -rel;
                    span = -span;
                }
                if (rel < 0.0f || rel > span) continue;
                const float t = rel / std::max(span, 0.01f);
                const float taper = std::sin(t * kPi);
                const float localInner = lerpf(rOuter, rInner, taper);
                if (r < localInner) continue;
                const float edgeNorm = (r - localInner) / std::max(rOuter - localInner, 0.5f);
                plot(x, y, z + edgeNorm * 0.5f, 0.0f, 0.0f, 0.45f + 0.55f * edgeNorm, mat, flags);
            }
        }
    }

    void drawHaloRing(float cx, float cy, float rOuter, float rInner, float z,
                      uint8_t mat, int spikes = 0, float spikeLen = 0.0f,
                      uint8_t flags = FLAG_EMISSIVE) {
        const float maxR = rOuter + spikeLen;
        const int minX = std::max(1, static_cast<int>(std::floor(cx - maxR - 1.0f)));
        const int maxX = std::min(kCell - 2, static_cast<int>(std::ceil(cx + maxR + 1.0f)));
        const int minY = std::max(1, static_cast<int>(std::floor(cy - maxR - 1.0f)));
        const int maxY = std::min(kCell - 2, static_cast<int>(std::ceil(cy + maxR + 1.0f)));
        for (int y = minY; y <= maxY; ++y) {
            for (int x = minX; x <= maxX; ++x) {
                const float dx = (x + 0.5f) - cx;
                const float dy = (y + 0.5f) - cy;
                const float r = std::hypot(dx, dy);
                float extra = 0.0f;
                if (spikes > 0) {
                    const float a = std::atan2(dy, dx);
                    const float tooth = std::pow(std::max(0.0f, std::cos(a * spikes)), 7.0f);
                    extra = spikeLen * tooth;
                }
                if (r >= rInner && r <= rOuter + extra) {
                    plot(x, y, z, dx / std::max(r, 1.0f), -dy / std::max(r, 1.0f), 0.72f, mat, flags);
                }
            }
        }
    }

    void shadeToRgba(std::vector<uint8_t>& sheetRgba, int col, int row) const {
        static constexpr int kBayer2x2[2][2] = {{0, 2}, {3, 1}};
        const Vec3 lightDir = Vec3{-0.42f, 0.72f, 0.55f}.normalized();
        const Vec3 viewDir = {0.0f, 0.0f, 1.0f};
        const Vec3 halfVec = (lightDir + viewDir).normalized();

        for (int y = 0; y < kCell; ++y) {
            const int texY = row * kCell + (kCell - 1 - y);
            uint8_t* dstRow = &sheetRgba[(texY * SpriteAtlas::kSheetW + col * kCell) * 4];
            for (int x = 0; x < kCell; ++x) {
                const CanvasPixel& px = buf_[y * kCell + x];
                uint8_t* dst = &dstRow[x * 4];

                if (px.mat == MAT_NONE) {
                    bool edge = false;
                    const int ox[4] = {-1, 1, 0, 0};
                    const int oy[4] = {0, 0, -1, 1};
                    for (int k = 0; k < 4; ++k) {
                        const int nx = x + ox[k];
                        const int ny = y + oy[k];
                        if (nx >= 0 && nx < kCell && ny >= 0 && ny < kCell) {
                            const CanvasPixel& nb = buf_[ny * kCell + nx];
                            if (nb.mat != MAT_NONE && !(nb.flags & FLAG_NO_OUTLINE)) {
                                edge = true;
                                break;
                            }
                        }
                    }
                    if (edge) {
                        dst[0] = 12;
                        dst[1] = 10;
                        dst[2] = 16;
                        dst[3] = 192;
                    } else {
                        dst[0] = dst[1] = dst[2] = dst[3] = 0;
                    }
                    continue;
                }

                if (px.mat >= MAT_COUNT) continue;
                const bool emissive = (px.flags & FLAG_EMISSIVE) != 0;
                float shade = 0.55f;
                if (emissive) {
                    shade = 0.52f + 0.48f * clampf(px.nz, 0.0f, 1.0f);
                } else {
                    const float ndotl = px.nx * lightDir.x + px.ny * lightDir.y + px.nz * lightDir.z;
                    const float wrap = clampf(ndotl * 0.56f + 0.48f, 0.0f, 1.0f);
                    float spec = 0.0f;
                    if (px.mat == MAT_STEEL || px.mat == MAT_BLADE_STEEL || px.mat == MAT_BRASS) {
                        const float ndoth = std::max(0.0f, px.nx * halfVec.x + px.ny * halfVec.y + px.nz * halfVec.z);
                        const float h2 = ndoth * ndoth;
                        const float h4 = h2 * h2;
                        spec = (h4 * h4 * h2) * 0.46f;
                    }
                    float crease = 0.0f;
                    if (y > 0 && buf_[(y - 1) * kCell + x].depth - px.depth > 1.15f) crease += 0.30f;
                    if (x > 0 && buf_[y * kCell + (x - 1)].depth - px.depth > 1.15f) crease += 0.24f;
                    shade = clampf(wrap + spec - crease, 0.0f, 1.0f);
                }

                const float dither = (kBayer2x2[y & 1][x & 1] - 1.5f) * 0.055f;
                const int idx = std::clamp(static_cast<int>(std::lround((shade + dither) * 4.0f)), 0, 4);
                const Rgb8 c = kRamps[px.mat][idx];
                dst[0] = c.r;
                dst[1] = c.g;
                dst[2] = c.b;
                dst[3] = emissive ? 255 : 192;
            }
        }
    }

private:
    std::vector<CanvasPixel> buf_;
};

struct AnimPose {
    int view = 0; // 0 = Front, 1 = Side, 2 = Back
    float bobY = 0.0f;
    float stride = 0.0f;
    float armLiftR = 0.0f;
    float armSwingL = 0.0f;
    float slashProgress = -1.0f;
    float windupGlow = 0.0f;
    float lean = 0.0f;
    float capeWave = 0.0f;
    float collapse = 0.0f;
    bool guardStance = false;
    bool stagger = false;
};

void drawKnightSprite(PixelCanvas& c, SpriteArchetype type, const AnimPose& p) {
    const bool warden = (type == SpriteArchetype::Warden);
    const bool pilgrim = (type == SpriteArchetype::Pilgrim);
    const bool spirit = (type == SpriteArchetype::Spirit);
    const uint8_t armorMat = pilgrim ? MAT_PILGRIM_CLOAK : (spirit ? MAT_SPIRIT_CLOTH : (warden ? MAT_STEEL : MAT_STEEL));
    const uint8_t legArmorMat = pilgrim ? MAT_PILGRIM_CLOAK : (spirit ? MAT_SPIRIT_CLOTH : MAT_DARK_IRON);
    const uint8_t trimMat = spirit ? MAT_GLOW_SPIRIT : (pilgrim ? MAT_WOOD : MAT_BRASS);
    const uint8_t cloakMat = spirit ? MAT_SPIRIT_CLOTH : (pilgrim ? MAT_PILGRIM_CLOAK : (warden ? MAT_CRIMSON : MAT_CRIMSON));
    const uint8_t trimFlag = spirit ? FLAG_EMISSIVE : FLAG_NONE;
    const float cx = 40.0f;
    const float groundY = 74.0f;

    if (p.collapse > 0.60f) {
        c.drawRibbon(cx - 4.0f, 59.0f, 12.0f, 0.2f, cx + 8.0f, 74.0f, 18.0f, 0.5f, cloakMat, 0.8f, p.capeWave, true, 4, trimFlag);
        c.drawPlate(cx - 7.0f, 62.0f, 7.5f, 1.6f, cx + 4.0f, 72.0f, 10.5f, 1.5f, armorMat, 1.4f, trimFlag);
        c.drawEllipsoid(cx - 11.0f, 65.5f, 4.6f, 4.2f, 2.5f, 3.0f, armorMat, trimFlag);
        if (!pilgrim && !spirit) {
            c.drawCapsule(cx - 13.0f, 62.0f, 0.9f, 3.2f, cx - 18.0f, 59.0f, 0.5f, 3.0f, trimMat);
            c.drawBlade(cx + 3.0f, 71.0f, 2.4f, cx + 24.0f, 73.0f, 2.4f, 1.6f, 0.35f, MAT_BLADE_STEEL);
            c.drawCapsule(cx + 3.0f, 68.5f, 0.9f, 2.6f, cx + 3.0f, 73.5f, 0.9f, 2.6f, trimMat);
        }
        return;
    }

    const float squash = p.collapse * 16.0f;
    const float dirSign = (p.view == 1) ? 1.0f : 0.0f;
    const float torsoX = cx + p.lean * 2.5f * dirSign;
    const float hipY = groundY - 22.0f + p.bobY + squash * 0.72f;
    const float waistY = hipY - 4.5f;
    const float shoulderY = waistY - 13.5f + squash * 0.28f;
    const float headY = shoulderY - 9.0f;

    if (p.view != 2) {
        const float capeTopW = (p.view == 1) ? 4.5f : 11.5f;
        const float capeBotW = (p.view == 1) ? 12.5f : 17.5f;
        const float capeBackX = (p.view == 1) ? (torsoX - 5.5f) : torsoX;
        c.drawRibbon(capeBackX, shoulderY - 1.0f, capeTopW, -3.5f,
                     capeBackX - p.lean * 5.5f, groundY - 3.0f, capeBotW, -4.5f,
                     cloakMat, 2.6f, p.capeWave, true, 5, trimFlag);
    }

    const float strideX = p.stride * (p.view == 1 ? 8.5f : 2.8f);
    const float liftL = std::max(0.0f, p.stride) * 3.5f;
    const float liftR = std::max(0.0f, -p.stride) * 3.5f;
    const float legSpread = (p.view == 1) ? 1.6f : 4.8f;

    if (spirit) {
        // Floating tattered ghostly shroud instead of heavy boots
        c.drawRibbon(torsoX, hipY - 4.0f, 6.8f, 0.6f,
                     torsoX - p.lean * 2.5f, groundY - 2.0f + p.bobY * 1.5f, 11.5f, 0.8f,
                     MAT_SPIRIT_CLOTH, 2.4f, p.capeWave, true, 5, FLAG_EMISSIVE);
    } else {
        auto drawLeg = [&](float sx, float dir, float lift, float zBase) {
            const float kx = torsoX + sx + dir * strideX * 0.45f;
            const float ky = groundY - 11.5f - lift;
            const float fx = torsoX + sx + dir * strideX;
            const float fy = groundY - 2.0f - lift;
            c.drawCapsule(torsoX + sx, hipY, 3.2f, zBase, kx, ky, 2.7f, zBase + 0.3f, MAT_DARK_IRON);
            c.drawCapsule(kx, ky, 2.6f, zBase + 0.3f, fx, fy, 2.9f, zBase + 0.3f, warden ? MAT_DARK_IRON : legArmorMat, trimFlag);
            c.drawEllipsoid(kx, ky, 2.6f, 2.2f, zBase + 1.8f, 1.4f, warden ? MAT_BRASS : armorMat, trimFlag);
            c.drawEllipsoid(fx + dirSign * 1.5f, fy + 0.5f, 3.2f, 1.9f, zBase + 0.8f, 1.4f, MAT_DARK_IRON);
        };
        drawLeg(-legSpread, -1.0f, liftL, 0.4f);
        drawLeg(+legSpread, +1.0f, liftR, 0.8f);
    }

    const float hipW = (p.view == 1) ? 5.6f : 7.8f;
    c.drawPlate(torsoX, waistY + 1.0f, hipW * 0.72f, 1.6f,
                torsoX, hipY + 7.5f, hipW * 1.15f, 1.4f, armorMat, 1.3f, trimFlag);
    if (!pilgrim && !spirit) {
        c.drawPlate(torsoX, waistY + 1.5f, 2.2f, 2.2f, torsoX, hipY + 9.0f, 3.0f, 2.0f, cloakMat, 0.6f);
    }
    c.drawCapsule(torsoX - hipW * 0.72f, waistY + 1.0f, 1.4f, 2.8f,
                  torsoX + hipW * 0.72f, waistY + 1.0f, 1.4f, 2.8f, MAT_DARK_IRON);
    if (p.view != 2) {
        c.drawEllipsoid(torsoX + dirSign * 2.2f, waistY + 1.0f, 1.8f, 1.7f, 4.0f, 1.2f, trimMat, trimFlag);
    }

    const float waistW = (p.view == 1) ? 4.4f : 5.6f;
    const float chestW = (p.view == 1) ? 6.6f : 9.2f;
    c.drawPlate(torsoX, shoulderY, chestW, 1.6f,
                torsoX, waistY + 1.0f, waistW, 1.4f, warden ? MAT_DARK_IRON : armorMat, 2.2f, trimFlag);
    c.drawPlate(torsoX, shoulderY - 3.0f, 4.2f, 2.4f, torsoX, shoulderY + 1.5f, 5.2f, 2.8f,
                (pilgrim || spirit) ? cloakMat : armorMat, 1.2f, trimFlag);

    if (!pilgrim && !spirit && p.view != 2) {
        const float frontX = torsoX + dirSign * 3.0f;
        c.drawCapsule(frontX - 4.8f, shoulderY + 2.5f, 0.85f, 4.4f, frontX, shoulderY + 6.5f, 0.9f, 5.0f, trimMat);
        c.drawCapsule(frontX + 4.8f, shoulderY + 2.5f, 0.85f, 4.4f, frontX, shoulderY + 6.5f, 0.9f, 5.0f, trimMat);
        c.drawEllipsoid(frontX, shoulderY + 3.2f, 1.9f, 1.9f, 5.2f, 1.2f, trimMat);
        c.drawPlate(torsoX, shoulderY - 1.5f, chestW * 0.92f, 3.0f,
                    torsoX, shoulderY + 2.2f, chestW * 0.65f, 3.4f, cloakMat, 0.8f);
    }

    if (p.view == 2) {
        c.drawRibbon(torsoX, shoulderY - 2.0f, 10.5f, 4.2f,
                     torsoX, groundY - 3.0f, 17.0f, 4.8f,
                     cloakMat, 2.6f, p.capeWave, true, 5, trimFlag);
    }

    const float pSpread = (p.view == 1) ? 2.2f : 9.8f;
    for (float s : {-1.0f, 1.0f}) {
        if (p.view == 1 && s < 0.0f) continue;
        const float px = torsoX + s * pSpread;
        const float py = shoulderY + 0.5f;
        c.drawPlate(px + s * 1.0f, py - 2.5f, 4.4f, 3.6f, px + s * 1.5f, py + 4.5f, 3.2f, 3.2f, armorMat, 1.6f, trimFlag);
        if (!pilgrim && !spirit) {
            c.drawCapsule(px - s * 2.5f, py - 2.2f, 0.85f, 5.0f, px + s * 3.8f, py - 0.5f, 0.85f, 5.0f, trimMat);
        }
    }

    const float headZ = (p.view == 2) ? 2.0f : 3.6f;
    c.drawEllipsoid(torsoX + dirSign * 0.8f, headY, (p.view == 1 ? 5.6f : 4.8f), 6.2f, headZ, 4.2f, armorMat, trimFlag);
    if (pilgrim || spirit) {
        c.drawTriangle(torsoX - 5.2f, headY - 1.5f, headZ,
                       torsoX + 5.2f, headY - 1.5f, headZ,
                       torsoX - dirSign * 4.5f, headY - 10.5f, headZ - 0.8f, cloakMat, trimFlag);
        if (p.view != 2) {
            c.drawEllipsoid(torsoX + dirSign * 2.4f, headY + 1.0f, 3.2f, 3.6f, headZ + 2.4f, 1.8f, MAT_MASK_DARK);
            if (spirit) {
                c.plot(int(torsoX + dirSign * 2.4f - 1.4f), int(headY + 0.5f), headZ + 5.5f, 0, 0, 1, MAT_GLOW_SPIRIT, FLAG_EMISSIVE);
                c.plot(int(torsoX + dirSign * 2.4f + 1.4f), int(headY + 0.5f), headZ + 5.5f, 0, 0, 1, MAT_GLOW_SPIRIT, FLAG_EMISSIVE);
            }
        }
    } else {
        if (p.view != 2) {
            const float vx = torsoX + dirSign * 3.0f;
            c.drawCapsule(vx - 3.6f, headY - 0.2f, 0.9f, headZ + 4.4f, vx + 3.6f, headY - 0.2f, 0.9f, headZ + 4.4f, trimMat);
            c.drawCapsule(vx - 3.2f, headY + 1.3f, 1.0f, headZ + 4.6f, vx + 3.2f, headY + 1.3f, 1.0f, headZ + 4.6f, MAT_MASK_DARK);
            if (p.view == 0) {
                c.drawCapsule(vx, headY + 1.5f, 0.8f, headZ + 4.5f, vx, headY + 4.6f, 0.7f, headZ + 4.3f, MAT_MASK_DARK);
            }
            const uint8_t eyeMat = warden ? MAT_GLOW_GOLD : MAT_GLOW_EMBER;
            if (p.view == 0) {
                c.plot(int(vx - 2), int(headY + 1.2f), headZ + 5.8f, 0, 0, 1, eyeMat, FLAG_EMISSIVE);
                c.plot(int(vx + 2), int(headY + 1.2f), headZ + 5.8f, 0, 0, 1, eyeMat, FLAG_EMISSIVE);
            } else {
                c.plot(int(vx + 1), int(headY + 1.2f), headZ + 5.8f, 0, 0, 1, eyeMat, FLAG_EMISSIVE);
            }
        }
        if (warden) {
            c.drawRibbon(torsoX - dirSign * 1.5f, headY - 7.0f, 2.8f, headZ + 1.5f,
                         torsoX - dirSign * 6.5f, headY + 2.5f, 3.8f, headZ - 0.5f, MAT_CRIMSON, 1.5f, p.capeWave, true, 2);
        }
        c.drawCapsule(torsoX, headY - 6.8f, 1.1f, headZ + 2.5f, torsoX - dirSign * 2.0f, headY - 2.0f, 1.2f, headZ + 1.0f, trimMat);

        const float wingH = warden ? 15.0f : 11.5f;
        const float wingW = warden ? 11.0f : 8.5f;
        const uint8_t wingMat = warden ? MAT_BRASS : MAT_STEEL;
        if (p.view == 1) {
            c.drawTriangle(torsoX - 1.0f, headY + 0.5f, headZ + 2.2f,
                           torsoX - 3.5f, headY - 4.5f, headZ + 2.0f,
                           torsoX - wingW, headY - wingH, headZ + 1.2f, wingMat);
            c.drawTriangle(torsoX - 2.0f, headY - 2.5f, headZ + 2.0f,
                           torsoX - 5.5f, headY - 6.0f, headZ + 1.8f,
                           torsoX - wingW * 0.85f, headY - wingH * 0.65f, headZ + 1.2f, wingMat);
        } else {
            for (float s : {-1.0f, 1.0f}) {
                c.drawTriangle(torsoX + s * 4.0f, headY + 0.5f, headZ + 1.2f,
                               torsoX + s * 4.8f, headY - 4.5f, headZ + 1.2f,
                               torsoX + s * (4.5f + wingW), headY - wingH, headZ + 0.8f, wingMat);
                c.drawTriangle(torsoX + s * 4.5f, headY - 2.5f, headZ + 1.2f,
                               torsoX + s * 7.5f, headY - 6.5f, headZ + 1.0f,
                               torsoX + s * (4.0f + wingW * 0.82f), headY - wingH * 0.62f, headZ + 0.8f, wingMat);
            }
        }
    }

    const float armLBaseX = torsoX - (p.view == 1 ? 1.0f : 10.5f);
    const float handLX = armLBaseX - (p.view == 1 ? -4.5f : 2.2f) + p.armSwingL * 4.0f;
    const float handLY = shoulderY + 13.0f - std::fabs(p.armSwingL) * 2.5f;
    if (p.view != 1 || p.guardStance || pilgrim) {
        c.drawCapsule(armLBaseX, shoulderY + 2.0f, 2.3f, 2.5f, handLX, handLY, 2.2f, 3.2f, MAT_DARK_IRON);
    }
    if (pilgrim) {
        c.drawCapsule(handLX, handLY + 1.0f, 0.7f, 3.6f, handLX, handLY + 4.0f, 0.7f, 3.6f, MAT_WOOD);
        c.drawEllipsoid(handLX, handLY + 6.5f, 2.8f, 3.2f, 4.0f, 2.2f, MAT_GLOW_GOLD, FLAG_EMISSIVE);
        const float shRX = torsoX + (p.view == 1 ? 2.5f : 10.5f);
        const float hRX = shRX + 3.5f;
        const float hRY = shoulderY + 11.0f;
        c.drawCapsule(shRX, shoulderY + 2.0f, 2.3f, 2.6f, hRX, hRY, 2.2f, 3.6f, MAT_PILGRIM_CLOAK);
        c.drawCapsule(hRX, groundY - 1.0f, 1.1f, 4.2f, hRX + 1.5f, headY - 4.0f, 1.2f, 4.2f, MAT_WOOD);
        return;
    }
    if (spirit) return;

    const float shRX = torsoX + (p.view == 1 ? 2.0f : 10.5f);
    float handRX = shRX + (p.view == 1 ? 7.0f : 3.5f);
    float handRY = shoulderY + 10.0f;
    float tipX = handRX + 16.0f;
    float tipY = handRY - 26.0f;

    if (p.guardStance) {
        handRX = torsoX + (p.view == 1 ? 7.0f : 5.5f);
        handRY = shoulderY + 9.0f;
        tipX = torsoX + (p.view == 1 ? 13.0f : -10.0f);
        tipY = shoulderY - 22.0f;
    } else if (p.stagger) {
        handRX = shRX + 7.5f;
        handRY = shoulderY + 12.0f;
        tipX = handRX + 15.0f;
        tipY = handRY + 13.0f;
    } else if (p.slashProgress >= 0.0f) {
        const float u = p.slashProgress;
        handRX = lerpf(shRX + 1.0f, torsoX + (p.view == 1 ? 10.5f : 2.0f), u);
        handRY = lerpf(shoulderY - 5.0f, shoulderY + 12.0f, u);
        const float ang = lerpf(-1.65f, 0.68f, u);
        tipX = handRX + std::cos(ang) * 30.0f;
        tipY = handRY + std::sin(ang) * 30.0f;
        if (u > 0.14f && u < 0.90f) {
            const uint8_t slashMat = warden ? MAT_SLASH_GOLD : MAT_SLASH_SILVER;
            c.drawCrescentSlash(torsoX + (p.view == 1 ? 5.0f : 3.0f), shoulderY + 3.0f,
                                32.0f, 22.0f, -95.0f, 45.0f,
                                6.8f, slashMat, FLAG_EMISSIVE | FLAG_NO_OUTLINE);
        }
    } else if (p.armLiftR > 0.45f) {
        const float lift = p.armLiftR;
        handRX = lerpf(shRX + 3.0f, torsoX + (p.view == 1 ? -1.5f : 9.0f), lift);
        handRY = lerpf(shoulderY + 9.0f, headY - 3.5f, lift);
        tipX = handRX - (p.view == 1 ? 22.0f : -14.0f);
        tipY = handRY - 18.0f;
    } else {
        handRY = shoulderY + 8.5f - p.armLiftR * 6.0f;
        tipX = handRX + (p.view == 1 ? 15.0f : 10.0f);
        tipY = handRY - 26.0f;
    }

    const float elbowX = (shRX + handRX) * 0.5f + 2.0f;
    const float elbowY = (shoulderY + handRY) * 0.5f + 2.5f;
    c.drawCapsule(shRX, shoulderY + 2.0f, 2.3f, 2.8f, elbowX, elbowY, 2.2f, 3.2f, MAT_DARK_IRON);
    c.drawCapsule(elbowX, elbowY, 2.2f, 3.2f, handRX, handRY, 2.2f, 4.2f, armorMat, trimFlag);

    const float bvx = tipX - handRX;
    const float bvy = tipY - handRY;
    const float blen = std::max(1.0f, std::hypot(bvx, bvy));
    const float bnx = -bvy / blen;
    const float bny = bvx / blen;
    const float guardX = handRX + (bvx / blen) * 3.5f;
    const float guardY = handRY + (bvy / blen) * 3.5f;
    const float pomX = handRX - (bvx / blen) * 4.5f;
    const float pomY = handRY - (bvy / blen) * 4.5f;

    c.drawCapsule(pomX, pomY, 1.3f, 4.6f, guardX, guardY, 1.2f, 4.6f, MAT_WOOD);
    c.drawEllipsoid(pomX, pomY, 1.9f, 1.9f, 4.8f, 1.0f, trimMat);
    c.drawCapsule(guardX - bnx * 5.8f, guardY - bny * 5.8f, 1.2f, 5.0f,
                  guardX + bnx * 5.8f, guardY + bny * 5.8f, 1.2f, 5.0f, trimMat);
    c.drawBlade(guardX, guardY, 4.8f, tipX, tipY, 4.8f, warden ? 2.5f : 2.1f, 0.35f,
                MAT_BLADE_STEEL, p.windupGlow > 0.45f ? FLAG_EMISSIVE : FLAG_NONE);
    if (p.windupGlow > 0.35f) {
        c.drawEllipsoid(tipX, tipY, 2.4f, 2.4f, 5.8f, 1.0f,
                        warden ? MAT_GLOW_GOLD : MAT_GLOW_EMBER, FLAG_EMISSIVE | FLAG_NO_OUTLINE);
    }
}

void drawSkeletonSprite(PixelCanvas& c, bool archer, const AnimPose& p) {
    const float cx = 40.0f;
    const float groundY = 74.0f;
    if (p.collapse > 0.60f) {
        c.drawRibbon(cx - 5.0f, 62.0f, 11.0f, 0.2f, cx + 10.0f, 74.0f, 16.0f, 0.4f,
                     archer ? MAT_EMERALD_ROBE : MAT_SHROUD, 0.5f, 0.0f, true, 3);
        c.drawEllipsoid(cx - 10.0f, 67.5f, 4.4f, 4.0f, 2.0f, 2.8f, MAT_BONE);
        c.drawCapsule(cx - 3.0f, 69.0f, 1.6f, 1.5f, cx + 9.0f, 71.0f, 1.6f, 1.5f, MAT_BONE);
        c.drawBlade(cx + 2.0f, 71.5f, 2.0f, cx + 21.0f, 73.0f, 2.0f, 1.4f, 0.3f, MAT_BLADE_STEEL);
        return;
    }

    const float squash = p.collapse * 16.0f;
    const float dirSign = (p.view == 1) ? 1.0f : 0.0f;
    const float torsoX = cx + p.lean * 2.5f * dirSign;
    const float hipY = groundY - 22.0f + p.bobY + squash * 0.72f;
    const float waistY = hipY - 5.5f;
    const float shoulderY = waistY - 12.5f + squash * 0.28f;
    const float headY = shoulderY - 9.0f;

    const float strideX = p.stride * (p.view == 1 ? 8.2f : 2.6f);
    const float liftL = std::max(0.0f, p.stride) * 3.2f;
    const float liftR = std::max(0.0f, -p.stride) * 3.2f;
    const float spread = (p.view == 1) ? 1.5f : 4.2f;
    c.drawCapsule(torsoX - spread, hipY, 2.0f, 0.5f, torsoX - spread - strideX * 0.5f, groundY - 11.0f - liftL, 1.8f, 0.7f, MAT_BONE);
    c.drawCapsule(torsoX - spread - strideX * 0.5f, groundY - 11.0f - liftL, 2.0f, 0.7f, torsoX - spread - strideX, groundY - 1.5f - liftL, 2.4f, 0.7f, MAT_DARK_IRON);
    c.drawCapsule(torsoX + spread, hipY, 2.0f, 0.8f, torsoX + spread + strideX * 0.5f, groundY - 11.0f - liftR, 1.8f, 1.0f, MAT_BONE);
    c.drawCapsule(torsoX + spread + strideX * 0.5f, groundY - 11.0f - liftR, 2.0f, 1.0f, torsoX + spread + strideX, groundY - 1.5f - liftR, 2.4f, 1.0f, MAT_DARK_IRON);

    c.drawRibbon(torsoX, hipY - 1.0f, 5.8f, 0.6f, torsoX, hipY + 9.5f, 7.6f, 0.6f,
                 archer ? MAT_EMERALD_ROBE : MAT_SHROUD, 1.2f, p.capeWave, true, 3);
    c.drawCapsule(torsoX, hipY, 2.0f, 1.0f, torsoX, shoulderY, 1.9f, 1.0f, MAT_BONE);
    const float ribW = (p.view == 1) ? 4.2f : 6.4f;
    for (int r = 0; r < 4; ++r) {
        const float ry = shoulderY + 1.5f + r * 2.8f;
        c.drawCapsule(torsoX - ribW, ry, 1.05f, 2.2f, torsoX + ribW, ry + 0.4f, 1.05f, 2.2f, MAT_BONE);
    }

    if (archer) {
        c.drawRibbon(torsoX - dirSign * 3.0f, shoulderY - 1.0f, (p.view == 1 ? 5.5f : 9.2f), p.view == 2 ? 3.5f : -2.5f,
                     torsoX - dirSign * 4.5f, hipY + 11.0f, (p.view == 1 ? 8.5f : 13.0f), p.view == 2 ? 3.8f : -3.5f,
                     MAT_EMERALD_ROBE, 2.0f, p.capeWave, true, 3);
        c.drawCapsule(torsoX - 3.5f, shoulderY + 6.0f, 1.9f, -1.5f, torsoX + 5.5f, shoulderY - 6.0f, 2.1f, -1.5f, MAT_WOOD);
    } else {
        c.drawRibbon(torsoX, shoulderY - 1.0f, 8.2f, p.view == 2 ? 2.5f : -2.0f,
                     torsoX, hipY + 4.0f, 10.5f, p.view == 2 ? 2.8f : -2.5f,
                     MAT_SHROUD, 1.6f, p.capeWave, true, 3);
    }

    const float headZ = (p.view == 2) ? 1.5f : 3.2f;
    c.drawEllipsoid(torsoX + dirSign * 0.8f, headY, 4.6f, 5.2f, headZ, 3.8f, MAT_BONE);
    if (archer) {
        c.drawEllipsoid(torsoX, headY - 0.6f, 5.9f, 6.1f, headZ - 0.5f, 4.2f, MAT_EMERALD_ROBE);
        c.drawTriangle(torsoX - 5.6f, headY - 2.0f, headZ, torsoX + 5.6f, headY - 2.0f, headZ,
                       torsoX - dirSign * 5.0f, headY - 10.5f, headZ - 1.0f, MAT_EMERALD_ROBE);
        if (p.view != 2) {
            c.drawEllipsoid(torsoX + dirSign * 2.2f, headY + 0.8f, 3.4f, 3.8f, headZ + 2.2f, 2.0f, MAT_MASK_DARK);
        }
    }
    if (p.view != 2) {
        const float fx = torsoX + dirSign * 2.5f;
        c.drawEllipsoid(fx - 1.6f, headY + 0.5f, 1.3f, 1.3f, headZ + 3.2f, 0.8f, MAT_MASK_DARK);
        c.drawEllipsoid(fx + 1.6f, headY + 0.5f, 1.3f, 1.3f, headZ + 3.2f, 0.8f, MAT_MASK_DARK);
        const uint8_t eyeMat = archer ? MAT_GLOW_SWAMP : MAT_GLOW_EMBER;
        c.plot(int(fx - 1.5f), int(headY + 0.5f), headZ + 4.6f, 0, 0, 1, eyeMat, FLAG_EMISSIVE);
        c.plot(int(fx + 1.5f), int(headY + 0.5f), headZ + 4.6f, 0, 0, 1, eyeMat, FLAG_EMISSIVE);
    }

    if (archer) {
        const float bowX = torsoX + (p.view == 1 ? 11.5f : -12.5f);
        const float bowY = shoulderY + 5.0f;
        c.drawCapsule(torsoX - 7.5f, shoulderY + 2.0f, 1.6f, 3.0f, bowX, bowY, 1.6f, 4.0f, MAT_BONE);
        c.drawCapsule(bowX - 2.5f, bowY - 14.0f, 1.2f, 4.2f, bowX + 3.0f, bowY, 1.4f, 4.4f, MAT_WOOD);
        c.drawCapsule(bowX + 3.0f, bowY, 1.4f, 4.4f, bowX - 2.5f, bowY + 14.0f, 1.2f, 4.2f, MAT_WOOD);
        const float pull = p.windupGlow > 0.2f ? 6.5f : 1.5f;
        c.drawCapsule(bowX - 2.5f, bowY - 14.0f, 0.5f, 4.0f, bowX - pull, bowY, 0.5f, 4.0f, MAT_BONE);
        c.drawCapsule(bowX - pull, bowY, 0.5f, 4.0f, bowX - 2.5f, bowY + 14.0f, 0.5f, 4.0f, MAT_BONE);
        c.drawCapsule(bowX - pull, bowY, 0.7f, 4.6f, bowX + 10.0f, bowY, 0.7f, 4.6f,
                      p.windupGlow > 0.3f ? MAT_GLOW_SWAMP : MAT_BLADE_STEEL,
                      p.windupGlow > 0.3f ? FLAG_EMISSIVE : FLAG_NONE);
    } else {
        if (p.view != 1) {
            c.drawEllipsoid(torsoX - 10.5f, shoulderY + 9.0f, 5.2f, 5.8f, 4.6f, 1.8f, MAT_DARK_IRON);
            c.drawEllipsoid(torsoX - 10.5f, shoulderY + 9.0f, 2.2f, 2.2f, 6.6f, 1.0f, MAT_BRASS);
        }
        const float shRX = torsoX + (p.view == 1 ? 2.0f : 8.5f);
        float handRX = shRX + (p.view == 1 ? 6.5f : 3.5f);
        float handRY = shoulderY + 9.5f;
        float tipX = handRX + 12.0f;
        float tipY = handRY - 19.0f;
        if (p.slashProgress >= 0.0f) {
            const float u = p.slashProgress;
            handRY = lerpf(shoulderY - 3.0f, shoulderY + 11.0f, u);
            const float ang = lerpf(-2.0f, 0.65f, u);
            tipX = handRX + std::cos(ang) * 23.0f * (p.view == 1 ? 1.0f : -1.0f);
            tipY = handRY + std::sin(ang) * 23.0f;
            if (u > 0.16f && u < 0.88f) {
                c.drawCrescentSlash(torsoX + 2.0f, shoulderY + 4.0f, 26.0f, 17.0f, -75.0f, 45.0f, 6.2f, MAT_SLASH_SILVER);
            }
        } else if (p.armLiftR > 0.45f) {
            handRY = shoulderY - 4.0f;
            tipX = handRX - 12.0f;
            tipY = handRY - 16.0f;
        }
        c.drawCapsule(shRX, shoulderY + 2.0f, 1.7f, 2.4f, handRX, handRY, 1.7f, 3.6f, MAT_BONE);
        c.drawBlade(handRX, handRY, 4.4f, tipX, tipY, 4.4f, 1.9f, 0.35f, MAT_BLADE_STEEL,
                    p.windupGlow > 0.4f ? FLAG_EMISSIVE : FLAG_NONE);
    }
}

void drawCasterSprite(PixelCanvas& c, SpriteArchetype type, const AnimPose& p) {
    const bool witch = (type == SpriteArchetype::Witch);
    const bool wizard = (type == SpriteArchetype::Wizard);
    const bool cantor = (type == SpriteArchetype::Cantor);
    const bool blood = (type == SpriteArchetype::BloodWitch);
    const bool arch = (type == SpriteArchetype::ArchWizard);
    const bool boss = (cantor || blood || arch);

    const uint8_t robeMat = witch ? MAT_EMERALD_ROBE : (cantor ? MAT_TEAL_VESTMENT : (blood ? MAT_CRIMSON : MAT_VIOLET_ROBE));
    const uint8_t trimMat = (witch || wizard) ? MAT_WOOD : (blood ? MAT_GLOW_BLOOD : MAT_BRASS);
    const uint8_t glowMat = witch ? MAT_GLOW_SWAMP : (cantor ? MAT_GLOW_GOLD : (blood ? MAT_GLOW_BLOOD : MAT_GLOW_ARCANE));

    const float cx = 40.0f;
    const float groundY = 74.0f;
    if (p.collapse > 0.60f) {
        c.drawRibbon(cx - 8.0f, 62.0f, 12.0f, 0.5f, cx + 10.0f, 74.0f, 17.0f, 0.5f, robeMat, 0.8f, p.capeWave, true, 4);
        c.drawEllipsoid(cx - 11.0f, 66.5f, 4.8f, 4.2f, 2.0f, 2.8f, cantor ? MAT_MASK_DARK : robeMat);
        if (boss) c.drawHaloRing(cx - 11.0f, 64.0f, 7.0f, 5.0f, 2.5f, MAT_BRASS, 6, 2.5f, FLAG_NONE);
        return;
    }

    const float squash = p.collapse * 16.0f;
    const float dirSign = (p.view == 1) ? 1.0f : 0.0f;
    const float torsoX = cx + p.lean * 2.0f * dirSign;
    const float hemY = groundY - 3.0f + p.bobY;
    const float waistY = hemY - 25.0f + squash * 0.72f;
    const float shoulderY = waistY - 14.5f + squash * 0.28f;
    const float headY = shoulderY - 9.0f;

    if (cantor) {
        c.drawHaloRing(torsoX, headY - 2.0f, 14.0f, 11.8f, -2.5f, MAT_GLOW_GOLD, 9, 4.8f, FLAG_EMISSIVE);
    } else if (arch) {
        c.drawHaloRing(torsoX, headY - 2.5f, 13.5f, 11.5f, -2.5f, MAT_GLOW_ARCANE, 8, 4.2f, FLAG_EMISSIVE);
    } else if (blood) {
        c.drawHaloRing(torsoX, headY - 1.5f, 13.0f, 11.2f, -2.5f, MAT_GLOW_BLOOD, 7, 3.8f, FLAG_EMISSIVE);
    }

    const float waistW = (p.view == 1) ? 4.4f : (boss ? 5.8f : 4.8f);
    const float skirtBotW = (p.view == 1) ? 12.5f : (boss ? 18.5f : 14.5f);
    const float chestW = (p.view == 1) ? 6.8f : (boss ? 10.5f : 8.2f);
    c.drawRibbon(torsoX, waistY, waistW, 1.4f, torsoX - p.lean * 2.0f, hemY, skirtBotW, 1.2f,
                 robeMat, 2.0f, p.capeWave, true, 5);
    c.drawPlate(torsoX, shoulderY, chestW, 1.6f, torsoX, waistY + 1.0f, waistW, 1.4f, robeMat, 1.8f);

    c.drawCapsule(torsoX - waistW * 0.9f, waistY, 1.3f, 2.8f, torsoX + waistW * 0.9f, waistY, 1.3f, 2.8f,
                  cantor || boss ? MAT_BRASS : MAT_DARK_IRON);
    c.drawRibbon(torsoX, hemY - 4.5f, skirtBotW * 0.92f, 2.0f, torsoX - p.lean * 2.0f, hemY, skirtBotW, 1.9f,
                 cantor || boss ? MAT_BRASS : MAT_SHROUD, 1.6f, p.capeWave, true, 4);

    if (p.view != 2) {
        c.drawRibbon(torsoX + dirSign * 2.0f, shoulderY + 1.5f, 3.0f, 3.0f,
                     torsoX + dirSign * 2.0f, hemY - 4.0f, 4.0f, 2.8f,
                     cantor ? MAT_BRASS : (arch ? MAT_GLOW_ARCANE : (blood ? MAT_DARK_IRON : MAT_SHROUD)),
                     0.7f, p.capeWave, false, 2);
    }

    const float mW = (p.view == 1) ? 7.8f : (boss ? 13.5f : 10.5f);
    c.drawPlate(torsoX, shoulderY - 2.0f, mW * 0.72f, 2.8f, torsoX, shoulderY + 6.0f, mW, 2.6f,
                cantor ? MAT_BRASS : (boss ? MAT_DARK_IRON : robeMat), 1.4f);

    const float headZ = (p.view == 2) ? 1.5f : 3.5f;
    c.drawEllipsoid(torsoX + dirSign * 0.8f, headY, 4.9f, 5.6f, headZ, 4.0f,
                    (cantor || blood) ? MAT_MASK_DARK : robeMat);
    if (p.view != 2) {
        const float fx = torsoX + dirSign * 2.5f;
        if (!cantor) {
            c.drawEllipsoid(fx, headY + 1.0f, 3.5f, 3.6f, headZ + 2.2f, 1.8f, MAT_MASK_DARK);
        } else {
            c.drawCapsule(fx - 1.6f, headY + 1.2f, 0.55f, headZ + 4.4f, fx - 1.6f, headY + 4.2f, 0.45f, headZ + 4.2f, MAT_BRASS);
            c.drawCapsule(fx + 1.6f, headY + 1.2f, 0.55f, headZ + 4.4f, fx + 1.6f, headY + 4.2f, 0.45f, headZ + 4.2f, MAT_BRASS);
        }
        c.plot(int(fx - 1.6f), int(headY + 0.5f), headZ + 5.2f, 0, 0, 1, glowMat, FLAG_EMISSIVE);
        c.plot(int(fx + 1.6f), int(headY + 0.5f), headZ + 5.2f, 0, 0, 1, glowMat, FLAG_EMISSIVE);
    }

    if (witch || wizard) {
        c.drawEllipsoid(torsoX, headY - 2.5f, 11.2f, 2.5f, headZ + 1.6f, 2.0f, robeMat);
        c.drawTriangle(torsoX - 6.2f, headY - 3.0f, headZ + 1.4f,
                       torsoX + 6.2f, headY - 3.0f, headZ + 1.4f,
                       torsoX + (witch ? 5.0f : -1.5f), headY - 19.5f, headZ + 0.6f, robeMat);
        if (wizard) {
            c.drawCapsule(torsoX - 5.5f, headY - 3.0f, 0.8f, headZ + 2.5f, torsoX + 5.5f, headY - 3.0f, 0.8f, headZ + 2.5f, MAT_BRASS);
        }
    } else if (blood) {
        for (float s : {-1.0f, 1.0f}) {
            c.drawCapsule(torsoX + s * 3.0f, headY - 4.0f, 1.2f, headZ + 2.0f,
                          torsoX + s * 9.5f, headY - 16.0f, 0.7f, headZ + 1.5f, MAT_BONE);
            c.drawCapsule(torsoX + s * 6.5f, headY - 9.5f, 0.9f, headZ + 1.8f,
                          torsoX + s * 4.5f, headY - 14.5f, 0.6f, headZ + 1.8f, MAT_GLOW_BLOOD, FLAG_EMISSIVE);
        }
    } else if (arch) {
        for (int s = -2; s <= 2; ++s) {
            const float sx = torsoX + s * 3.8f;
            const float sy = headY - 11.5f - (2 - std::abs(s)) * 2.4f + std::sin(p.capeWave + s) * 1.0f;
            c.drawTriangle(sx - 1.6f, sy + 4.0f, headZ + 2.0f, sx + 1.6f, sy + 4.0f, headZ + 2.0f,
                           sx, sy - 4.5f, headZ + 2.0f, s == 0 ? MAT_GLOW_ARCANE : MAT_MASK_DARK,
                           s == 0 ? FLAG_EMISSIVE : FLAG_NONE);
        }
    } else if (cantor) {
        c.drawTriangle(torsoX - 5.2f, headY - 3.0f, headZ + 2.0f,
                       torsoX + 5.2f, headY - 3.0f, headZ + 2.0f,
                       torsoX, headY - 16.5f, headZ + 2.0f, MAT_BRASS);
    }

    if (p.view != 1) {
        const float shLX = torsoX - (boss ? 11.5f : 9.5f);
        const float hLX = shLX - 3.0f;
        const float hLY = shoulderY + 10.0f - p.armLiftR * 9.0f;
        c.drawCapsule(shLX, shoulderY + 2.0f, 2.2f, 2.6f, hLX, hLY, 2.0f, 3.6f, robeMat);
        if (p.windupGlow > 0.25f || p.slashProgress >= 0.0f) {
            c.drawEllipsoid(hLX - 1.0f, hLY - 4.0f, 2.6f, 2.6f, 5.5f, 1.5f, glowMat, FLAG_EMISSIVE | FLAG_NO_OUTLINE);
        }
    }

    const float shRX = torsoX + (p.view == 1 ? 2.5f : (boss ? 11.5f : 9.5f));
    const float staffLift = p.armLiftR * 10.0f;
    const float handRX = shRX + (p.view == 1 ? 7.5f : 4.0f);
    const float handRY = shoulderY + 9.0f - staffLift;
    c.drawCapsule(shRX, shoulderY + 2.0f, 2.3f, 2.8f, handRX, handRY, 2.2f, 4.0f, robeMat);
    const float staffTopX = handRX + (p.slashProgress >= 0.0f ? 6.0f : 2.0f);
    const float staffTopY = handRY - 23.0f;
    const float staffBotX = handRX - 1.5f;
    const float staffBotY = std::min(hemY, handRY + 22.0f);
    c.drawCapsule(staffBotX, staffBotY, 1.25f, 4.2f, staffTopX, staffTopY, 1.45f, 4.2f, trimMat);
    c.drawEllipsoid(staffTopX, staffTopY - 2.0f, boss ? 3.8f : 3.0f, boss ? 4.2f : 3.2f, 5.2f, 2.5f,
                    glowMat, FLAG_EMISSIVE);
    if (p.windupGlow > 0.25f || p.slashProgress >= 0.0f) {
        c.drawHaloRing(staffTopX, staffTopY - 2.0f, 7.5f + p.windupGlow * 3.0f, 5.8f + p.windupGlow * 2.5f,
                       6.0f, glowMat, 6, 2.5f, FLAG_EMISSIVE | FLAG_NO_OUTLINE);
    }
}

void buildAnimPose(SpriteAnim anim, int frameIdx, int view, AnimPose& out) {
    out = AnimPose{};
    out.view = view;
    switch (anim) {
        case SpriteAnim::Idle: {
            const float ph = (frameIdx / 4.0f) * kTwoPi;
            out.bobY = std::sin(ph) * 1.1f;
            out.capeWave = ph;
            out.armLiftR = 0.05f * std::sin(ph);
            break;
        }
        case SpriteAnim::Move: {
            const float ph = (frameIdx / 6.0f) * kTwoPi;
            out.stride = std::sin(ph);
            out.bobY = -std::fabs(std::cos(ph)) * 2.2f;
            out.armSwingL = -out.stride;
            out.armLiftR = 0.18f + 0.12f * std::sin(ph);
            out.lean = 0.65f;
            out.capeWave = ph;
            break;
        }
        case SpriteAnim::Windup: {
            const float u = frameIdx / 3.0f;
            out.armLiftR = lerpf(0.35f, 1.0f, u);
            out.windupGlow = u;
            out.lean = -0.35f * u;
            out.capeWave = u * 2.2f;
            break;
        }
        case SpriteAnim::Attack: {
            const float u = frameIdx / 3.0f;
            out.slashProgress = u;
            out.lean = 1.1f * std::sin(u * kHalfPi);
            out.stride = 0.8f;
            out.capeWave = 3.0f + u * 2.5f;
            break;
        }
        case SpriteAnim::Stagger: {
            const float u = frameIdx / 2.0f;
            out.stagger = true;
            out.lean = -0.9f * (1.0f - u * 0.4f);
            out.bobY = 1.5f;
            out.capeWave = u * 1.5f;
            break;
        }
        case SpriteAnim::Dead: {
            out.collapse = frameIdx / 3.0f;
            out.capeWave = frameIdx * 0.8f;
            break;
        }
        case SpriteAnim::Guard: {
            out.guardStance = true;
            out.bobY = frameIdx * 0.6f;
            out.capeWave = frameIdx * 1.2f;
            break;
        }
        case SpriteAnim::Recover: {
            const float u = frameIdx / 1.0f;
            out.lean = lerpf(0.7f, 0.15f, u);
            out.armLiftR = lerpf(-0.4f, 0.1f, u);
            out.capeWave = 4.0f + u;
            break;
        }
    }
}

void drawArchetypeFrame(PixelCanvas& c, SpriteArchetype type, SpriteAnim anim, int frameIdx, int view) {
    c.clear();
    AnimPose pose;
    buildAnimPose(anim, frameIdx, view, pose);
    switch (type) {
        case SpriteArchetype::Knight:
        case SpriteArchetype::Warden:
        case SpriteArchetype::Pilgrim:
        case SpriteArchetype::Spirit:
            drawKnightSprite(c, type, pose);
            break;
        case SpriteArchetype::Skeleton:
            drawSkeletonSprite(c, false, pose);
            break;
        case SpriteArchetype::Archer:
            drawSkeletonSprite(c, true, pose);
            break;
        case SpriteArchetype::Witch:
        case SpriteArchetype::Wizard:
        case SpriteArchetype::Cantor:
        case SpriteArchetype::BloodWitch:
        case SpriteArchetype::ArchWizard:
            drawCasterSprite(c, type, pose);
            break;
        case SpriteArchetype::Count:
            break;
    }
}

}  // namespace

SpriteAtlas::~SpriteAtlas() {
    destroy();
}

void SpriteAtlas::generateSheetPixels(SpriteArchetype type, std::vector<uint8_t>& outRgba) {
    outRgba.assign(static_cast<size_t>(kSheetW) * kSheetH * 4u, 0);
    PixelCanvas canvas;

    auto emitClip = [&](int startIndex, SpriteAnim anim, int frames, int views) {
        for (int v = 0; v < views; ++v) {
            for (int f = 0; f < frames; ++f) {
                const int idx = startIndex + v * frames + f;
                const int col = idx % kCols;
                const int row = idx / kCols;
                drawArchetypeFrame(canvas, type, anim, f, v);
                canvas.shadeToRgba(outRgba, col, row);
            }
        }
    };

    emitClip(0, SpriteAnim::Idle, 4, 3);
    emitClip(12, SpriteAnim::Move, 6, 3);
    emitClip(30, SpriteAnim::Windup, 4, 2);
    emitClip(40, SpriteAnim::Attack, 4, 2);
    emitClip(48, SpriteAnim::Stagger, 3, 2);
    for (int f = 0; f < 4; ++f) {
        drawArchetypeFrame(canvas, type, SpriteAnim::Dead, f, 0);
        canvas.shadeToRgba(outRgba, (54 + f) % kCols, (54 + f) / kCols);
        drawArchetypeFrame(canvas, type, SpriteAnim::Dead, f, 1);
        canvas.shadeToRgba(outRgba, (60 + f) % kCols, (60 + f) / kCols);
    }
    emitClip(64, SpriteAnim::Guard, 2, 2);
    emitClip(68, SpriteAnim::Recover, 2, 2);
}

void SpriteAtlas::build() {
    destroy();
    // Sheets are generated lazily on first draw so startup on low-end devices is instant.
    MeshData q;
    MeshBuilder::addQuad(q,
                         {-0.5f, 0.0f, 0.0f},
                         {0.5f, 0.0f, 0.0f},
                         {0.5f, 1.0f, 0.0f},
                         {-0.5f, 1.0f, 0.0f},
                         {0.0f, 0.0f, 1.0f},
                         {0.0f, 0.0f},
                         {1.0f, 0.0f},
                         {1.0f, 1.0f},
                         {0.0f, 1.0f});
    quadMesh_ = q.uploadToGpu();
    built_ = true;
}

void SpriteAtlas::destroy() {
    for (auto& tex : sheets_) {
        TextureLoader::destroyTexture(tex);
    }
    quadMesh_.destroy();
    built_ = false;
}

GLuint SpriteAtlas::getTexture(SpriteArchetype type) {
    const size_t idx = static_cast<size_t>(type);
    if (idx >= sheets_.size()) return 0;
    if (sheets_[idx].id == 0) {
        std::vector<uint8_t> pixels;
        generateSheetPixels(type, pixels);
        sheets_[idx] = TextureLoader::createFromRgba(pixels.data(), kSheetW, kSheetH, TextureWrap::ClampToEdge);
    }
    return sheets_[idx].id;
}

SpriteAtlas::FrameSample SpriteAtlas::sampleFrame(SpriteAnim anim,
                                                  float animTimeSec,
                                                  float animDurationSec,
                                                  float entityYawRad,
                                                  const Vec3& entityPos,
                                                  const Vec3& cameraPos,
                                                  bool forwardIsPosZ) {
    const Vec3 fwd = forwardIsPosZ
        ? Vec3{std::sin(entityYawRad), 0.0f, std::cos(entityYawRad)}
        : Vec3{-std::sin(entityYawRad), 0.0f, -std::cos(entityYawRad)};
    Vec3 toCam{cameraPos.x - entityPos.x, 0.0f, cameraPos.z - entityPos.z};
    toCam = toCam.normalized();
    const float dotF = Vec3::dot(fwd, toCam);
    const float crossY = fwd.z * toCam.x - fwd.x * toCam.z;

    int view = 0;
    bool flipX = false;
    if (dotF >= 0.45f) {
        view = 0;
    } else if (dotF <= -0.50f && (anim == SpriteAnim::Idle || anim == SpriteAnim::Move)) {
        view = 2;
    } else {
        view = 1;
        flipX = (crossY < 0.0f);
    }

    int startCell = 0;
    int frames = 4;
    bool loop = true;
    switch (anim) {
        case SpriteAnim::Idle:
            startCell = view * 4;
            frames = 4;
            break;
        case SpriteAnim::Move:
            startCell = 12 + view * 6;
            frames = 6;
            break;
        case SpriteAnim::Windup:
            startCell = 30 + (view == 1 ? 4 : 0);
            frames = 4;
            loop = false;
            break;
        case SpriteAnim::Attack:
            startCell = 40 + (view == 1 ? 4 : 0);
            frames = 4;
            loop = false;
            break;
        case SpriteAnim::Stagger:
            startCell = 48 + (view == 1 ? 3 : 0);
            frames = 3;
            loop = false;
            break;
        case SpriteAnim::Dead:
            startCell = (view == 1 ? 60 : 54);
            frames = 4;
            loop = false;
            break;
        case SpriteAnim::Guard:
            startCell = 64 + (view == 1 ? 2 : 0);
            frames = 2;
            break;
        case SpriteAnim::Recover:
            startCell = 68 + (view == 1 ? 2 : 0);
            frames = 2;
            loop = false;
            break;
    }

    int frame = 0;
    if (loop) {
        const float fps = (anim == SpriteAnim::Move) ? 10.0f : 4.5f;
        frame = static_cast<int>(std::floor(std::max(0.0f, animTimeSec) * fps)) % frames;
    } else {
        const float dur = std::max(animDurationSec, 1e-3f);
        const float t = clampf(animTimeSec / dur, 0.0f, 0.999f);
        frame = std::min(frames - 1, static_cast<int>(std::floor(t * frames)));
    }

    const int cell = startCell + frame;
    const int col = cell % kCols;
    const int row = cell / kCols;

    const float u0 = (col * kCell + 0.5f) / static_cast<float>(kSheetW);
    const float u1 = ((col + 1) * kCell - 0.5f) / static_cast<float>(kSheetW);
    const float v0 = (row * kCell + 0.5f) / static_cast<float>(kSheetH);
    const float v1 = ((row + 1) * kCell - 0.5f) / static_cast<float>(kSheetH);

    return {{u0, v0}, {u1, v1}, flipX};
}

}  // namespace psx
