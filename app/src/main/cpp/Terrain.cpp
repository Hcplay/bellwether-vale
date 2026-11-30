#include "Terrain.h"

#include <cmath>

namespace psx {

namespace {

constexpr Vec2 kSideRoads[][2] = {
    {{-4, -61}, {-31, -72}}, {{-31, -72}, {-55, -88}}, {{-55, -88}, {-69, -96}},
    {{-69, -96}, {-56, -114}}, {{-56, -114}, {-4, -126}},
    {{6, -133}, {27, -142}}, {{27, -142}, {51, -157}}, {{51, -157}, {70, -163}},
    {{70, -163}, {65, -184}}, {{65, -184}, {39, -188}}, {{39, -188}, {4, -197}},
    {{14, -228}, {33, -242}}, {{33, -242}, {52, -272}}, {{52, -272}, {31, -284}},
    {{31, -284}, {8, -256}}
};

float sideRoadMask(float x, float z) {
    float best = 1500.0f;
    for (const auto& road : kSideRoads) {
        const float dx = road[1].x - road[0].x;
        const float dz = road[1].y - road[0].y;
        const float t = clampf(((x - road[0].x) * dx + (z - road[0].y) * dz) / (dx * dx + dz * dz), 0, 1);
        const float px = x - (road[0].x + dx * t);
        const float pz = z - (road[0].y + dz * t);
        best = std::min(best, px * px + pz * pz);
    }
    return 1.0f - smoothstepf(1.9f, 2.9f, std::sqrt(best));
}

inline float hillNoise(float x, float z) {
    const float n1 = std::sin(x * 0.068f + 0.4f) * std::cos(z * 0.062f - 0.3f);
    const float n2 = std::sin(x * 0.145f - z * 0.115f) * 0.45f;
    const float n3 = std::cos((x + z) * 0.23f) * 0.18f;
    return n1 + n2 + n3;
}

}  // namespace

float Terrain::roadCenterX(float z) {
    if (z > -48.0f) return 0.0f;
    if (z > -122.0f) {
        return std::sin((z + 48.0f) * 0.055f) * 7.5f;
    }
    if (z > -196.0f) {
        return std::sin((z + 48.0f) * 0.055f) * 5.0f * (1.0f - smoothstepf(-162.0f, -182.0f, z));
    }
    return 0.0f;
}

float Terrain::roadMask(float x, float z) {
    const float cx = roadCenterX(z);
    const float dx = std::fabs(x - cx);
    float halfWidth = 3.2f;
    // Widen around boss arenas & graveyard center
    if (z < -158.0f && z > -186.0f) {
        halfWidth = 14.0f;
    } else if (z < -222.0f && z > -262.0f) {
        halfWidth = 18.0f;
    }
    const float mainRoad = 1.0f - smoothstepf(halfWidth - 1.2f, halfWidth + 1.2f, dx);
    return std::max(mainRoad, sideRoadMask(x, z));
}

float Terrain::sampleHeight(float x, float z) {
    // Base elevation curve across the 4 zones
    float baseH = 0.0f;
    if (z > -52.0f) {
        baseH = 0.0f;
    } else if (z > -120.0f) {
        // Gentle graveyard & village undulation
        baseH = 0.35f * smoothstepf(-52.0f, -72.0f, z);
    } else if (z > -198.0f) {
        // Swamp mire basin
        const float sink = smoothstepf(-120.0f, -142.0f, z) * (1.0f - smoothstepf(-184.0f, -200.0f, z));
        baseH = 0.35f - 0.85f * sink;
    } else {
        // Rising Obsidian Causeway up to Arch-Wizard Sanctum (+4.5m)
        baseH = 0.35f + 4.15f * smoothstepf(-198.0f, -228.0f, z);
    }

    // Rolling hills off the road & arenas
    const float road = roadMask(x, z);
    const float gateFlatten = 1.0f - smoothstepf(-36.0f, -48.0f, z);
    const float witchArena = 1.0f - smoothstepf(14.0f, 22.0f, std::hypot(x, z + 172.0f));
    const float wizardArena = 1.0f - smoothstepf(18.0f, 26.0f, std::hypot(x, z + 242.0f));
    const float flatMask = clampf(std::max(road, std::max(gateFlatten, std::max(witchArena, wizardArena))), 0.0f, 1.0f);

    float hills = hillNoise(x, z) * 1.45f;
    // Perimeter mountains/ridges to naturally frame the playable valley
    const float edgeX = smoothstepf(84.0f, 110.0f, std::fabs(x));
    const float edgeZ = smoothstepf(-287.0f, -310.0f, z);
    const float ridge = (edgeX + edgeZ) * 8.0f;

    return baseH + hills * (1.0f - flatMask * 0.92f) + ridge;
}

Vec3 Terrain::sampleNormal(float x, float z) {
    constexpr float eps = 0.45f;
    const float hL = sampleHeight(x - eps, z);
    const float hR = sampleHeight(x + eps, z);
    const float hD = sampleHeight(x, z - eps);
    const float hU = sampleHeight(x, z + eps);
    return Vec3{hL - hR, 2.0f * eps, hD - hU}.normalized();
}

void Terrain::buildMeshes(MeshData& outAshGround,
                          MeshData& outMossGround,
                          MeshData& outRoad,
                          MeshData& outObsidian) {
    outAshGround.clear();
    outMossGround.clear();
    outRoad.clear();
    outObsidian.clear();

    constexpr float kStep = 2.0f;
    const int cols = static_cast<int>(std::ceil((kMaxX - kMinX) / kStep));
    const int rows = static_cast<int>(std::ceil((kMaxZ - kMinZ) / kStep));

    auto addQuadCell = [](MeshData& dst, float x0, float z0, float x1, float z1,
                          const Vec3& p00, const Vec3& p10, const Vec3& p11, const Vec3& p01,
                          const Vec3& n00, const Vec3& n10, const Vec3& n11, const Vec3& n01,
                          uint32_t c00, uint32_t c10, uint32_t c11, uint32_t c01,
                          float uvScale) {
        const uint32_t base = static_cast<uint32_t>(dst.vertices.size());
        dst.vertices.push_back({p00, n00, {x0 * uvScale, z0 * uvScale}, c00});
        dst.vertices.push_back({p10, n10, {x1 * uvScale, z0 * uvScale}, c10});
        dst.vertices.push_back({p11, n11, {x1 * uvScale, z1 * uvScale}, c11});
        dst.vertices.push_back({p01, n01, {x0 * uvScale, z1 * uvScale}, c01});
        // CCW upward-facing triangles
        dst.indices.push_back(base + 0);
        dst.indices.push_back(base + 2);
        dst.indices.push_back(base + 1);
        dst.indices.push_back(base + 0);
        dst.indices.push_back(base + 3);
        dst.indices.push_back(base + 2);
    };

    for (int r = 0; r < rows; ++r) {
        const float z0 = kMinZ + static_cast<float>(r) * kStep;
        const float z1 = std::min(z0 + kStep, kMaxZ);
        const float zMid = 0.5f * (z0 + z1);
        for (int c = 0; c < cols; ++c) {
            const float x0 = kMinX + static_cast<float>(c) * kStep;
            const float x1 = std::min(x0 + kStep, kMaxX);
            const float xMid = 0.5f * (x0 + x1);

            const Vec3 p00 = {x0, sampleHeight(x0, z0), z0};
            const Vec3 p10 = {x1, sampleHeight(x1, z0), z0};
            const Vec3 p11 = {x1, sampleHeight(x1, z1), z1};
            const Vec3 p01 = {x0, sampleHeight(x0, z1), z1};

            const Vec3 n00 = sampleNormal(x0, z0);
            const Vec3 n10 = sampleNormal(x1, z0);
            const Vec3 n11 = sampleNormal(x1, z1);
            const Vec3 n01 = sampleNormal(x0, z1);

            const float rm = roadMask(xMid, zMid);
            const float shade = clampf(0.86f + 0.14f * std::sin(xMid * 0.17f + zMid * 0.13f), 0.72f, 1.05f);
            const uint32_t col = packRgba8(
                static_cast<uint8_t>(215.0f * shade),
                static_cast<uint8_t>(215.0f * shade),
                static_cast<uint8_t>(210.0f * shade));

            if (zMid < -198.0f) {
                // Obsidian Spire Zone
                const uint32_t obsCol = rm > 0.45f
                    ? packRgba8(210, 196, 235)
                    : packRgba8(165, 155, 185);
                addQuadCell(outObsidian, x0, z0, x1, z1, p00, p10, p11, p01, n00, n10, n11, n01,
                            obsCol, obsCol, obsCol, obsCol, 0.25f);
            } else if (rm > 0.52f) {
                addQuadCell(outRoad, x0, z0, x1, z1, p00, p10, p11, p01, n00, n10, n11, n01,
                            col, col, col, col, 0.34f);
            } else if (zMid < -118.0f) {
                addQuadCell(outMossGround, x0, z0, x1, z1, p00, p10, p11, p01, n00, n10, n11, n01,
                            col, col, col, col, 0.22f);
            } else {
                addQuadCell(outAshGround, x0, z0, x1, z1, p00, p10, p11, p01, n00, n10, n11, n01,
                            col, col, col, col, 0.22f);
            }
        }
    }
}

}  // namespace psx
