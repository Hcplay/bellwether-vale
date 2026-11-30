#include "MeshBuilder.h"

#include <cmath>
#include <utility>

namespace psx {

namespace {

inline uint32_t multiplyRgba8(uint32_t a, uint32_t b) {
    if (b == 0xFFFFFFFFu) return a;
    if (a == 0xFFFFFFFFu) return b;
    uint32_t r = ((a & 0xFFu) * (b & 0xFFu)) / 255u;
    uint32_t g = (((a >> 8) & 0xFFu) * ((b >> 8) & 0xFFu)) / 255u;
    uint32_t bl = (((a >> 16) & 0xFFu) * ((b >> 16) & 0xFFu)) / 255u;
    uint32_t al = (((a >> 24) & 0xFFu) * ((b >> 24) & 0xFFu)) / 255u;
    return r | (g << 8) | (bl << 16) | (al << 24);
}

inline Vec3 transformNormalMat4(const Mat4& m, const Vec3& n) {
    // Cofactor matrix of upper-left 3x3 for accurate normal transform under non-uniform scale
    const float a00 = m.m[0], a01 = m.m[4], a02 = m.m[8];
    const float a10 = m.m[1], a11 = m.m[5], a12 = m.m[9];
    const float a20 = m.m[2], a21 = m.m[6], a22 = m.m[10];

    const float c00 = a11 * a22 - a12 * a21;
    const float c01 = a12 * a20 - a10 * a22;
    const float c02 = a10 * a21 - a11 * a20;

    const float c10 = a02 * a21 - a01 * a22;
    const float c11 = a00 * a22 - a02 * a20;
    const float c12 = a01 * a20 - a00 * a21;

    const float c20 = a01 * a12 - a02 * a11;
    const float c21 = a02 * a10 - a00 * a12;
    const float c22 = a00 * a11 - a01 * a10;

    Vec3 out{
        c00 * n.x + c01 * n.y + c02 * n.z,
        c10 * n.x + c11 * n.y + c12 * n.z,
        c20 * n.x + c21 * n.y + c22 * n.z
    };
    Vec3 norm = out.normalized();
    return (norm.lengthSq() > 1e-8f) ? norm : Vec3{0.0f, 1.0f, 0.0f};
}

}  // namespace

// ============================================================================
// GpuMesh
// ============================================================================

GpuMesh::~GpuMesh() {
    destroy();
}

GpuMesh::GpuMesh(GpuMesh&& other) noexcept
    : vao(other.vao),
      vbo(other.vbo),
      ebo(other.ebo),
      indexCount(other.indexCount),
      primitiveMode(other.primitiveMode) {
    other.vao = 0;
    other.vbo = 0;
    other.ebo = 0;
    other.indexCount = 0;
}

GpuMesh& GpuMesh::operator=(GpuMesh&& other) noexcept {
    if (this != &other) {
        destroy();
        vao = other.vao;
        vbo = other.vbo;
        ebo = other.ebo;
        indexCount = other.indexCount;
        primitiveMode = other.primitiveMode;
        other.vao = 0;
        other.vbo = 0;
        other.ebo = 0;
        other.indexCount = 0;
    }
    return *this;
}

void GpuMesh::destroy() {
    if (ebo != 0) {
        glDeleteBuffers(1, &ebo);
        ebo = 0;
    }
    if (vbo != 0) {
        glDeleteBuffers(1, &vbo);
        vbo = 0;
    }
    if (vao != 0) {
        glDeleteVertexArrays(1, &vao);
        vao = 0;
    }
    indexCount = 0;
}

void GpuMesh::draw() const {
    if (!isValid()) return;
    glBindVertexArray(vao);
    glDrawElements(primitiveMode, indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

// ============================================================================
// MeshData
// ============================================================================

void MeshData::clear() {
    vertices.clear();
    indices.clear();
}

void MeshData::append(const MeshData& other, const Mat4& transform, uint32_t tintRgba) {
    if (other.empty()) return;
    const uint32_t baseVertex = static_cast<uint32_t>(vertices.size());
    vertices.reserve(vertices.size() + other.vertices.size());
    indices.reserve(indices.size() + other.indices.size());

    for (const Vertex& src : other.vertices) {
        Vertex dst;
        dst.pos = transform.transformPoint(src.pos);
        dst.normal = transformNormalMat4(transform, src.normal);
        dst.uv = src.uv;
        dst.colorRgba = multiplyRgba8(src.colorRgba, tintRgba);
        vertices.push_back(dst);
    }
    for (uint32_t idx : other.indices) {
        indices.push_back(baseVertex + idx);
    }
}

GpuMesh MeshData::uploadToGpu() const {
    GpuMesh mesh;
    if (empty()) return mesh;

    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glGenBuffers(1, &mesh.ebo);

    glBindVertexArray(mesh.vao);

    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)),
                 vertices.data(),
                 GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(indices.size() * sizeof(uint32_t)),
                 indices.data(),
                 GL_STATIC_DRAW);

    // loc 0: pos (vec3)
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, pos)));

    // loc 1: normal (vec3)
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, normal)));

    // loc 2: uv (vec2)
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, uv)));

    // loc 3: colorRgba (4 normalized unsigned bytes)
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, colorRgba)));

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

    mesh.indexCount = static_cast<GLsizei>(indices.size());
    mesh.primitiveMode = GL_TRIANGLES;
    return mesh;
}

// ============================================================================
// MeshBuilder Primitives
// ============================================================================

void MeshBuilder::addQuad(MeshData& out,
                          const Vec3& p0, const Vec3& p1,
                          const Vec3& p2, const Vec3& p3,
                          const Vec3& normal,
                          const Vec2& uv0, const Vec2& uv1,
                          const Vec2& uv2, const Vec2& uv3,
                          uint32_t colorRgba) {
    const uint32_t base = static_cast<uint32_t>(out.vertices.size());
    out.vertices.push_back({p0, normal, uv0, colorRgba});
    out.vertices.push_back({p1, normal, uv1, colorRgba});
    out.vertices.push_back({p2, normal, uv2, colorRgba});
    out.vertices.push_back({p3, normal, uv3, colorRgba});

    out.indices.push_back(base + 0);
    out.indices.push_back(base + 1);
    out.indices.push_back(base + 2);
    out.indices.push_back(base + 0);
    out.indices.push_back(base + 2);
    out.indices.push_back(base + 3);
}

void MeshBuilder::addBoxUvRect(MeshData& out,
                               const Vec3& center,
                               const Vec3& halfExtents,
                               const Vec2& uvMin,
                               const Vec2& uvMax,
                               uint32_t colorRgba) {
    const float x0 = center.x - halfExtents.x, x1 = center.x + halfExtents.x;
    const float y0 = center.y - halfExtents.y, y1 = center.y + halfExtents.y;
    const float z0 = center.z - halfExtents.z, z1 = center.z + halfExtents.z;

    const Vec2 u00{uvMin.x, uvMin.y};
    const Vec2 u10{uvMax.x, uvMin.y};
    const Vec2 u11{uvMax.x, uvMax.y};
    const Vec2 u01{uvMin.x, uvMax.y};

    // +Z Front
    addQuad(out, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1},
            {0.0f, 0.0f, 1.0f}, u00, u10, u11, u01, colorRgba);
    // -Z Back
    addQuad(out, {x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0},
            {0.0f, 0.0f, -1.0f}, u00, u10, u11, u01, colorRgba);
    // +X Right
    addQuad(out, {x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1},
            {1.0f, 0.0f, 0.0f}, u00, u10, u11, u01, colorRgba);
    // -X Left
    addQuad(out, {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0},
            {-1.0f, 0.0f, 0.0f}, u00, u10, u11, u01, colorRgba);
    // +Y Top
    addQuad(out, {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0},
            {0.0f, 1.0f, 0.0f}, u00, u10, u11, u01, colorRgba);
    // -Y Bottom
    addQuad(out, {x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1},
            {0.0f, -1.0f, 0.0f}, u00, u10, u11, u01, colorRgba);
}

void MeshBuilder::addBoxBounds(MeshData& out,
                               const Vec3& minPt,
                               const Vec3& maxPt,
                               float metersPerTile,
                               uint32_t colorRgba) {
    const float invTile = (metersPerTile > 1e-4f) ? (1.0f / metersPerTile) : 0.5f;
    const float x0 = minPt.x, x1 = maxPt.x;
    const float y0 = minPt.y, y1 = maxPt.y;
    const float z0 = minPt.z, z1 = maxPt.z;

    const float dx = std::fabs(x1 - x0) * invTile;
    const float dy = std::fabs(y1 - y0) * invTile;
    const float dz = std::fabs(z1 - z0) * invTile;

    // +Z Front
    addQuad(out, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1},
            {0.0f, 0.0f, 1.0f}, {0, 0}, {dx, 0}, {dx, dy}, {0, dy}, colorRgba);
    // -Z Back
    addQuad(out, {x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0},
            {0.0f, 0.0f, -1.0f}, {0, 0}, {dx, 0}, {dx, dy}, {0, dy}, colorRgba);
    // +X Right
    addQuad(out, {x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1},
            {1.0f, 0.0f, 0.0f}, {0, 0}, {dz, 0}, {dz, dy}, {0, dy}, colorRgba);
    // -X Left
    addQuad(out, {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0},
            {-1.0f, 0.0f, 0.0f}, {0, 0}, {dz, 0}, {dz, dy}, {0, dy}, colorRgba);
    // +Y Top
    addQuad(out, {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0},
            {0.0f, 1.0f, 0.0f}, {0, 0}, {dx, 0}, {dx, dz}, {0, dz}, colorRgba);
    // -Y Bottom
    addQuad(out, {x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1},
            {0.0f, -1.0f, 0.0f}, {0, 0}, {dx, 0}, {dx, dz}, {0, dz}, colorRgba);
}

void MeshBuilder::addGabledMerlon(MeshData& out,
                                  const Vec3& baseCenter,
                                  float widthX,
                                  float baseHeight,
                                  float gableHeight,
                                  float depthZ,
                                  float metersPerTile,
                                  uint32_t colorRgba) {
    const float hx = widthX * 0.5f;
    const float hz = depthZ * 0.5f;
    const float x0 = baseCenter.x - hx, x1 = baseCenter.x + hx;
    const float y0 = baseCenter.y;
    const float y1 = baseCenter.y + baseHeight;
    const float yPeak = y1 + gableHeight;
    const float z0 = baseCenter.z - hz, z1 = baseCenter.z + hz;
    const float invTile = (metersPerTile > 1e-4f) ? (1.0f / metersPerTile) : 0.5f;

    // Rectangular base (skip top face, gable sits on it)
    const float dx = widthX * invTile;
    const float dy = baseHeight * invTile;
    const float dz = depthZ * invTile;
    addQuad(out, {x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1},
            {0, 0, 1}, {0, 0}, {dx, 0}, {dx, dy}, {0, dy}, colorRgba);
    addQuad(out, {x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0},
            {0, 0, -1}, {0, 0}, {dx, 0}, {dx, dy}, {0, dy}, colorRgba);
    addQuad(out, {x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1},
            {1, 0, 0}, {0, 0}, {dz, 0}, {dz, dy}, {0, dy}, colorRgba);
    addQuad(out, {x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0},
            {-1, 0, 0}, {0, 0}, {dz, 0}, {dz, dy}, {0, dy}, colorRgba);

    // Pitched gable slopes running along Z (ridge along Z at baseCenter.x)
    const float slopeLen = std::sqrt(hx * hx + gableHeight * gableHeight) * invTile;
    const Vec3 nLeft = Vec3{-gableHeight, hx, 0.0f}.normalized();
    const Vec3 nRight = Vec3{gableHeight, hx, 0.0f}.normalized();

    // Left slope (-X side)
    addQuad(out,
            {x0, y1, z0}, {x0, y1, z1},
            {baseCenter.x, yPeak, z1}, {baseCenter.x, yPeak, z0},
            nLeft,
            {0, 0}, {dz, 0}, {dz, slopeLen}, {0, slopeLen},
            colorRgba);

    // Right slope (+X side)
    addQuad(out,
            {x1, y1, z1}, {x1, y1, z0},
            {baseCenter.x, yPeak, z0}, {baseCenter.x, yPeak, z1},
            nRight,
            {0, 0}, {dz, 0}, {dz, slopeLen}, {0, slopeLen},
            colorRgba);

    // Front (+Z) and Back (-Z) gable triangles
    const float gh = gableHeight * invTile;
    uint32_t bF = static_cast<uint32_t>(out.vertices.size());
    out.vertices.push_back({{x0, y1, z1}, {0, 0, 1}, {0, 0}, colorRgba});
    out.vertices.push_back({{x1, y1, z1}, {0, 0, 1}, {dx, 0}, colorRgba});
    out.vertices.push_back({{baseCenter.x, yPeak, z1}, {0, 0, 1}, {dx * 0.5f, gh}, colorRgba});
    out.indices.push_back(bF + 0);
    out.indices.push_back(bF + 1);
    out.indices.push_back(bF + 2);

    uint32_t bB = static_cast<uint32_t>(out.vertices.size());
    out.vertices.push_back({{x1, y1, z0}, {0, 0, -1}, {0, 0}, colorRgba});
    out.vertices.push_back({{x0, y1, z0}, {0, 0, -1}, {dx, 0}, colorRgba});
    out.vertices.push_back({{baseCenter.x, yPeak, z0}, {0, 0, -1}, {dx * 0.5f, gh}, colorRgba});
    out.indices.push_back(bB + 0);
    out.indices.push_back(bB + 1);
    out.indices.push_back(bB + 2);
}

void MeshBuilder::addSteppedArchway(MeshData& out,
                                    const Vec3& centerBottom,
                                    float openingWidth,
                                    float jambHeight,
                                    float archRadius,
                                    float depthZ,
                                    float wallWidthTotal,
                                    float wallHeightTotal,
                                    int archSegments,
                                    float metersPerTile,
                                    uint32_t colorRgba) {
    const float invTile = (metersPerTile > 1e-4f) ? (1.0f / metersPerTile) : 0.5f;
    const float halfOpen = openingWidth * 0.5f;
    const float halfWall = wallWidthTotal * 0.5f;
    const float zFront = centerBottom.z + depthZ * 0.5f;
    const float zBack = centerBottom.z - depthZ * 0.5f;
    const float yBase = centerBottom.y;
    const float ySpring = yBase + jambHeight;
    const float yCrown = ySpring + archRadius;
    const float yTop = yBase + wallHeightTotal;

    // Left and right solid masonry piers
    if (halfWall > halfOpen + 1e-3f) {
        addBoxBounds(out,
                     {centerBottom.x - halfWall, yBase, zBack},
                     {centerBottom.x - halfOpen, yTop, zFront},
                     metersPerTile, colorRgba);
        addBoxBounds(out,
                     {centerBottom.x + halfOpen, yBase, zBack},
                     {centerBottom.x + halfWall, yTop, zFront},
                     metersPerTile, colorRgba);
    }

    // Solid lintel masonry above arch crown
    if (yTop > yCrown + 1e-3f) {
        addBoxBounds(out,
                     {centerBottom.x - halfOpen, yCrown, zBack},
                     {centerBottom.x + halfOpen, yTop, zFront},
                     metersPerTile, colorRgba);
    }

    // Faceted arch spandrels & soffit (underside) between ySpring and yCrown
    const int segs = (archSegments < 2) ? 2 : archSegments;
    const float dz = depthZ * invTile;

    for (int i = 0; i < segs; ++i) {
        const float a0 = kPi * (static_cast<float>(i) / static_cast<float>(segs));
        const float a1 = kPi * (static_cast<float>(i + 1) / static_cast<float>(segs));

        // Note: cos(0) = +1 (right jamb), cos(pi) = -1 (left jamb)
        const float x0 = centerBottom.x + halfOpen * std::cos(a0);
        const float y0 = ySpring + archRadius * std::sin(a0);
        const float x1 = centerBottom.x + halfOpen * std::cos(a1);
        const float y1 = ySpring + archRadius * std::sin(a1);

        // Arch soffit (underside facing inward toward opening center)
        const Vec3 soffitN = Vec3{-(std::cos(a0) + std::cos(a1)),
                                  -(std::sin(a0) + std::sin(a1)),
                                  0.0f}.normalized();
        const float arcStep = (kPi * archRadius / static_cast<float>(segs)) * invTile;
        addQuad(out,
                {x0, y0, zFront}, {x0, y0, zBack},
                {x1, y1, zBack}, {x1, y1, zFront},
                soffitN,
                {i * arcStep, 0}, {i * arcStep, dz},
                {(i + 1) * arcStep, dz}, {(i + 1) * arcStep, 0},
                colorRgba);

        // Front (+Z) spandrel quad filling from arch curve up to yCrown
        const float u0 = (x0 - (centerBottom.x - halfOpen)) * invTile;
        const float u1 = (x1 - (centerBottom.x - halfOpen)) * invTile;
        const float v0 = (y0 - ySpring) * invTile;
        const float v1 = (y1 - ySpring) * invTile;
        const float vTop = (yCrown - ySpring) * invTile;

        // Front (+Z): (x1, y1) -> (x0, y0) -> (x0, yCrown) -> (x1, yCrown)
        addQuad(out,
                {x1, y1, zFront}, {x0, y0, zFront},
                {x0, yCrown, zFront}, {x1, yCrown, zFront},
                {0, 0, 1},
                {u1, v1}, {u0, v0}, {u0, vTop}, {u1, vTop},
                colorRgba);

        // Back (-Z): (x0, y0) -> (x1, y1) -> (x1, yCrown) -> (x0, yCrown)
        addQuad(out,
                {x0, y0, zBack}, {x1, y1, zBack},
                {x1, yCrown, zBack}, {x0, yCrown, zBack},
                {0, 0, -1},
                {u0, v0}, {u1, v1}, {u1, vTop}, {u0, vTop},
                colorRgba);
    }
}

void MeshBuilder::addArchTrimRing(MeshData& out,
                                  const Vec3& archSpringCenter,
                                  float innerRadius,
                                  float outerRadius,
                                  float depthZ,
                                  int archSegments,
                                  float metersPerTile,
                                  uint32_t colorRgba) {
    const int segs = (archSegments < 2) ? 2 : archSegments;
    const float invTile = (metersPerTile > 1e-4f) ? (1.0f / metersPerTile) : 0.8f;
    const float zFront = archSpringCenter.z + depthZ * 0.5f;
    const float zBack = archSpringCenter.z - depthZ * 0.5f;
    const float dz = depthZ * invTile;

    for (int i = 0; i < segs; ++i) {
        const float a0 = kPi * (static_cast<float>(i) / static_cast<float>(segs));
        const float a1 = kPi * (static_cast<float>(i + 1) / static_cast<float>(segs));

        const float c0 = std::cos(a0), s0 = std::sin(a0);
        const float c1 = std::cos(a1), s1 = std::sin(a1);

        const float ix0 = archSpringCenter.x + innerRadius * c0;
        const float iy0 = archSpringCenter.y + innerRadius * s0;
        const float ix1 = archSpringCenter.x + innerRadius * c1;
        const float iy1 = archSpringCenter.y + innerRadius * s1;

        const float ox0 = archSpringCenter.x + outerRadius * c0;
        const float oy0 = archSpringCenter.y + outerRadius * s0;
        const float ox1 = archSpringCenter.x + outerRadius * c1;
        const float oy1 = archSpringCenter.y + outerRadius * s1;

        const float t0 = static_cast<float>(i) / static_cast<float>(segs) * 2.0f;
        const float t1 = static_cast<float>(i + 1) / static_cast<float>(segs) * 2.0f;

        // Front face (+Z)
        addQuad(out,
                {ix1, iy1, zFront}, {ix0, iy0, zFront},
                {ox0, oy0, zFront}, {ox1, oy1, zFront},
                {0, 0, 1},
                {t1, 0}, {t0, 0}, {t0, 0.5f}, {t1, 0.5f},
                colorRgba);

        // Back face (-Z)
        addQuad(out,
                {ix0, iy0, zBack}, {ix1, iy1, zBack},
                {ox1, oy1, zBack}, {ox0, oy0, zBack},
                {0, 0, -1},
                {t0, 0}, {t1, 0}, {t1, 0.5f}, {t0, 0.5f},
                colorRgba);

        // Inner soffit
        const Vec3 nIn = Vec3{-(c0 + c1), -(s0 + s1), 0.0f}.normalized();
        addQuad(out,
                {ix0, iy0, zFront}, {ix0, iy0, zBack},
                {ix1, iy1, zBack}, {ix1, iy1, zFront},
                nIn,
                {t0, 0}, {t0, dz}, {t1, dz}, {t1, 0},
                colorRgba);

        // Outer extrados
        const Vec3 nOut = Vec3{(c0 + c1), (s0 + s1), 0.0f}.normalized();
        addQuad(out,
                {ox1, oy1, zFront}, {ox1, oy1, zBack},
                {ox0, oy0, zBack}, {ox0, oy0, zFront},
                nOut,
                {t1, 0}, {t1, dz}, {t0, dz}, {t0, 0},
                colorRgba);
    }
}

void MeshBuilder::addStaircase(MeshData& out,
                               const Vec3& bottomCenter,
                               float widthX,
                               int stepCount,
                               float stepRun,
                               float stepRise,
                               bool ascendTowardPosZ,
                               float metersPerTile,
                               uint32_t colorRgba) {
    if (stepCount <= 0) return;
    const float hx = widthX * 0.5f;
    const float x0 = bottomCenter.x - hx;
    const float x1 = bottomCenter.x + hx;
    const float dirZ = ascendTowardPosZ ? 1.0f : -1.0f;
    const float invTile = (metersPerTile > 1e-4f) ? (1.0f / metersPerTile) : 0.5f;
    const float uSpan = widthX * invTile;

    // Note: in TextureLoader, v=1.0 is top of image (tread), v=0.0 is bottom (riser)
    for (int i = 0; i < stepCount; ++i) {
        const float yBot = bottomCenter.y + static_cast<float>(i) * stepRise;
        const float yTop = yBot + stepRise;
        const float zFront = bottomCenter.z + dirZ * static_cast<float>(i) * stepRun;
        const float zBack = zFront + dirZ * stepRun;

        const float zMin = std::fmin(zFront, zBack);
        const float zMax = std::fmax(zFront, zBack);

        // Top tread face (UV v in [0.52, 0.98] -> worn stone tread half of stair_stone.tga)
        addQuad(out,
                {x0, yTop, zMax}, {x1, yTop, zMax},
                {x1, yTop, zMin}, {x0, yTop, zMin},
                {0.0f, 1.0f, 0.0f},
                {0.0f, 0.52f}, {uSpan, 0.52f}, {uSpan, 0.98f}, {0.0f, 0.98f},
                colorRgba);

        // Vertical riser face (UV v in [0.02, 0.48] -> dark shadowed riser half)
        if (ascendTowardPosZ) {
            // Riser faces -Z
            addQuad(out,
                    {x1, yBot, zFront}, {x0, yBot, zFront},
                    {x0, yTop, zFront}, {x1, yTop, zFront},
                    {0.0f, 0.0f, -1.0f},
                    {0.0f, 0.02f}, {uSpan, 0.02f}, {uSpan, 0.48f}, {0.0f, 0.48f},
                    colorRgba);
        } else {
            // Riser faces +Z
            addQuad(out,
                    {x0, yBot, zFront}, {x1, yBot, zFront},
                    {x1, yTop, zFront}, {x0, yTop, zFront},
                    {0.0f, 0.0f, 1.0f},
                    {0.0f, 0.02f}, {uSpan, 0.02f}, {uSpan, 0.48f}, {0.0f, 0.48f},
                    colorRgba);
        }

        // Solid side cheeks down to bottomCenter.y so no gaps show from courtyard angles
        const float sideHeight = (yTop - bottomCenter.y) * invTile;
        const float runTile = stepRun * invTile;
        addQuad(out,
                {x1, bottomCenter.y, zMax}, {x1, bottomCenter.y, zMin},
                {x1, yTop, zMin}, {x1, yTop, zMax},
                {1.0f, 0.0f, 0.0f},
                {0.0f, 0.0f}, {runTile, 0.0f}, {runTile, sideHeight}, {0.0f, sideHeight},
                colorRgba);
        addQuad(out,
                {x0, bottomCenter.y, zMin}, {x0, bottomCenter.y, zMax},
                {x0, yTop, zMax}, {x0, yTop, zMin},
                {-1.0f, 0.0f, 0.0f},
                {0.0f, 0.0f}, {runTile, 0.0f}, {runTile, sideHeight}, {0.0f, sideHeight},
                colorRgba);
    }
}

void MeshBuilder::addSlopedBeam(MeshData& out,
                                const Vec3& startBottomCenter,
                                const Vec3& endBottomCenter,
                                float widthX,
                                float heightY,
                                float metersPerTile,
                                uint32_t colorRgba) {
    const float hx = widthX * 0.5f;
    const float invTile = (metersPerTile > 1e-4f) ? (1.0f / metersPerTile) : 0.5f;

    Vec3 delta = endBottomCenter - startBottomCenter;
    float len = delta.length();
    if (len < 1e-4f) return;

    // Build oriented along YZ/XYZ slope while keeping cross-section vertical in Y & X
    Vec3 dirXZ{delta.x, 0.0f, delta.z};
    float xzLen = dirXZ.length();
    Vec3 right{1.0f, 0.0f, 0.0f};
    if (xzLen > 1e-4f) {
        Vec3 fwdXZ = dirXZ / xzLen;
        right = Vec3::cross(fwdXZ, Vec3{0.0f, 1.0f, 0.0f}).normalized();
    }

    const Vec3 rOff = right * hx;
    const Vec3 upOff{0.0f, heightY, 0.0f};

    const Vec3 sBL = startBottomCenter - rOff;
    const Vec3 sBR = startBottomCenter + rOff;
    const Vec3 sTL = sBL + upOff;
    const Vec3 sTR = sBR + upOff;

    const Vec3 eBL = endBottomCenter - rOff;
    const Vec3 eBR = endBottomCenter + rOff;
    const Vec3 eTL = eBL + upOff;
    const Vec3 eTR = eBR + upOff;

    const float uLen = len * invTile;
    const float vH = heightY * invTile;
    const float vW = widthX * invTile;

    const Vec3 fwd = delta.normalized();
    const Vec3 slopeUp = Vec3::cross(right, fwd).normalized();

    // Top face
    addQuad(out, sTL, sTR, eTR, eTL, slopeUp,
            {0, 0}, {vW, 0}, {vW, uLen}, {0, uLen}, colorRgba);
    // Bottom face
    addQuad(out, eBL, eBR, sBR, sBL, -slopeUp,
            {0, 0}, {vW, 0}, {vW, uLen}, {0, uLen}, colorRgba);
    // Right face
    addQuad(out, sBR, eBR, eTR, sTR, right,
            {0, 0}, {uLen, 0}, {uLen, vH}, {0, vH}, colorRgba);
    // Left face
    addQuad(out, eBL, sBL, sTL, eTL, -right,
            {0, 0}, {uLen, 0}, {uLen, vH}, {0, vH}, colorRgba);
    // Start cap
    addQuad(out, sBR, sBL, sTL, sTR, -fwd,
            {0, 0}, {vW, 0}, {vW, vH}, {0, vH}, colorRgba);
    // End cap
    addQuad(out, eBL, eBR, eTR, eTL, fwd,
            {0, 0}, {vW, 0}, {vW, vH}, {0, vH}, colorRgba);
}

void MeshBuilder::addCylinder(MeshData& out,
                              float radiusBottom,
                              float radiusTop,
                              float height,
                              int radialSegments,
                              int heightSegments,
                              bool capped,
                              const Vec2& uvMin,
                              const Vec2& uvMax,
                              uint32_t colorRgba,
                              bool centeredY) {
    const float y0 = centeredY ? (-height * 0.5f) : 0.0f;
    const int hSegs = (heightSegments < 1) ? 1 : heightSegments;
    std::vector<Vec2> profile;
    profile.reserve(static_cast<size_t>(hSegs) + 1u);
    for (int i = 0; i <= hSegs; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(hSegs);
        profile.push_back({lerpf(radiusBottom, radiusTop, t), y0 + t * height});
    }
    addLatheProfile(out, profile, radialSegments, uvMin, uvMax, colorRgba);

    if (!capped) return;
    const int segs = (radialSegments < 3) ? 3 : radialSegments;
    const Vec2 uvCenter = (uvMin + uvMax) * 0.5f;
    const Vec2 uvRad = (uvMax - uvMin) * 0.45f;

    if (radiusTop > 1e-4f) {
        const float yTop = y0 + height;
        const uint32_t cIdx = static_cast<uint32_t>(out.vertices.size());
        out.vertices.push_back({{0.0f, yTop, 0.0f}, {0.0f, 1.0f, 0.0f}, uvCenter, colorRgba});
        for (int i = 0; i <= segs; ++i) {
            float a = kTwoPi * (static_cast<float>(i) / static_cast<float>(segs));
            float ca = std::cos(a), sa = std::sin(a);
            out.vertices.push_back({
                {radiusTop * ca, yTop, -radiusTop * sa},
                {0.0f, 1.0f, 0.0f},
                {uvCenter.x + ca * uvRad.x, uvCenter.y + sa * uvRad.y},
                colorRgba
            });
        }
        for (int i = 0; i < segs; ++i) {
            out.indices.push_back(cIdx);
            out.indices.push_back(cIdx + 1 + static_cast<uint32_t>(i));
            out.indices.push_back(cIdx + 2 + static_cast<uint32_t>(i));
        }
    }

    if (radiusBottom > 1e-4f) {
        const uint32_t cIdx = static_cast<uint32_t>(out.vertices.size());
        out.vertices.push_back({{0.0f, y0, 0.0f}, {0.0f, -1.0f, 0.0f}, uvCenter, colorRgba});
        for (int i = 0; i <= segs; ++i) {
            float a = kTwoPi * (static_cast<float>(i) / static_cast<float>(segs));
            float ca = std::cos(a), sa = std::sin(a);
            out.vertices.push_back({
                {radiusBottom * ca, y0, -radiusBottom * sa},
                {0.0f, -1.0f, 0.0f},
                {uvCenter.x + ca * uvRad.x, uvCenter.y + sa * uvRad.y},
                colorRgba
            });
        }
        for (int i = 0; i < segs; ++i) {
            out.indices.push_back(cIdx);
            out.indices.push_back(cIdx + 2 + static_cast<uint32_t>(i));
            out.indices.push_back(cIdx + 1 + static_cast<uint32_t>(i));
        }
    }
}

void MeshBuilder::addLatheProfile(MeshData& out,
                                  const std::vector<Vec2>& profileRY,
                                  int radialSegments,
                                  const Vec2& uvMin,
                                  const Vec2& uvMax,
                                  uint32_t colorRgba) {
    if (profileRY.size() < 2) return;
    const int segs = (radialSegments < 3) ? 3 : radialSegments;
    const int rings = static_cast<int>(profileRY.size());
    const uint32_t baseVertex = static_cast<uint32_t>(out.vertices.size());

    for (int r = 0; r < rings; ++r) {
        const float vNorm = static_cast<float>(r) / static_cast<float>(rings - 1);
        const float v = lerpf(uvMin.y, uvMax.y, vNorm);
        const float rad = profileRY[static_cast<size_t>(r)].x;
        const float y = profileRY[static_cast<size_t>(r)].y;

        // Compute radial slope normal from neighbor profile points
        const Vec2& prev = profileRY[static_cast<size_t>(r > 0 ? r - 1 : r)];
        const Vec2& next = profileRY[static_cast<size_t>(r + 1 < rings ? r + 1 : r)];
        float dr = next.x - prev.x;
        float dy = next.y - prev.y;
        float len = std::sqrt(dr * dr + dy * dy);
        float nr = (len > 1e-5f) ? (dy / len) : 1.0f;
        float ny = (len > 1e-5f) ? (-dr / len) : 0.0f;

        for (int s = 0; s <= segs; ++s) {
            const float uNorm = static_cast<float>(s) / static_cast<float>(segs);
            const float u = lerpf(uvMin.x, uvMax.x, uNorm);
            const float a = kTwoPi * uNorm;
            const float ca = std::cos(a);
            const float sa = std::sin(a);

            Vec3 pos{rad * ca, y, -rad * sa};
            Vec3 nrm = Vec3{nr * ca, ny, -nr * sa}.normalized();
            out.vertices.push_back({pos, nrm, {u, v}, colorRgba});
        }
    }

    const uint32_t stride = static_cast<uint32_t>(segs + 1);
    for (int r = 0; r < rings - 1; ++r) {
        for (int s = 0; s < segs; ++s) {
            uint32_t i0 = baseVertex + static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
            uint32_t i1 = i0 + 1;
            uint32_t i2 = i0 + stride;
            uint32_t i3 = i2 + 1;

            out.indices.push_back(i0);
            out.indices.push_back(i1);
            out.indices.push_back(i3);

            out.indices.push_back(i0);
            out.indices.push_back(i3);
            out.indices.push_back(i2);
        }
    }
}

void MeshBuilder::addDome(MeshData& out,
                          float radius,
                          int rings,
                          int sectors,
                          bool fullSphere,
                          const Vec2& uvMin,
                          const Vec2& uvMax,
                          uint32_t colorRgba) {
    const int rCount = (rings < 2) ? 2 : rings;
    const float phiStart = fullSphere ? -kHalfPi : 0.0f;
    const float phiEnd = kHalfPi;

    std::vector<Vec2> profile;
    profile.reserve(static_cast<size_t>(rCount) + 1u);
    for (int i = 0; i <= rCount; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(rCount);
        float phi = lerpf(phiStart, phiEnd, t);
        profile.push_back({radius * std::cos(phi), radius * std::sin(phi)});
    }
    addLatheProfile(out, profile, sectors, uvMin, uvMax, colorRgba);
}

void MeshBuilder::addCrossedFoliageCard(MeshData& out,
                                        const Vec3& center,
                                        float width,
                                        float height,
                                        int cardCount,
                                        uint32_t colorRgba) {
    const int count = (cardCount < 1) ? 1 : cardCount;
    const float hw = width * 0.5f;
    const float hh = height * 0.5f;

    for (int i = 0; i < count; ++i) {
        float angle = kPi * (static_cast<float>(i) / static_cast<float>(count));
        float ca = std::cos(angle);
        float sa = std::sin(angle);
        Vec3 right{ca * hw, 0.0f, -sa * hw};
        Vec3 nrm{sa, 0.25f, ca};
        nrm = nrm.normalized();

        Vec3 p0 = center - right + Vec3{0.0f, -hh, 0.0f};
        Vec3 p1 = center + right + Vec3{0.0f, -hh, 0.0f};
        Vec3 p2 = center + right + Vec3{0.0f, +hh, 0.0f};
        Vec3 p3 = center - right + Vec3{0.0f, +hh, 0.0f};

        // Front & back so foliage reads regardless of camera angle
        addQuad(out, p0, p1, p2, p3, nrm, {0, 0}, {1, 0}, {1, 1}, {0, 1}, colorRgba);
        addQuad(out, p1, p0, p3, p2, -nrm, {1, 0}, {0, 0}, {0, 1}, {1, 1}, colorRgba);
    }
}

GpuMesh MeshBuilder::createSkyDome(float radius, int rings, int sectors) {
    MeshData data;
    const int rCount = (rings < 4) ? 4 : rings;
    const int sCount = (sectors < 8) ? 8 : sectors;

    for (int r = 0; r <= rCount; ++r) {
        const float v = static_cast<float>(r) / static_cast<float>(rCount);
        // Span slightly below horizon (-0.25 rad) up to zenith (+pi/2)
        const float phi = lerpf(-0.25f, kHalfPi, v);
        const float y = radius * std::sin(phi);
        const float ringR = radius * std::cos(phi);

        for (int s = 0; s <= sCount; ++s) {
            const float u = static_cast<float>(s) / static_cast<float>(sCount);
            const float theta = u * kTwoPi;
            const float x = ringR * std::cos(theta);
            const float z = -ringR * std::sin(theta);
            Vec3 pos{x, y, z};
            Vec3 inwardN = (-pos).normalized();
            data.vertices.push_back({pos, inwardN, {u, v}, 0xFFFFFFFFu});
        }
    }

    const uint32_t stride = static_cast<uint32_t>(sCount + 1);
    for (int r = 0; r < rCount; ++r) {
        for (int s = 0; s < sCount; ++s) {
            uint32_t i0 = static_cast<uint32_t>(r) * stride + static_cast<uint32_t>(s);
            uint32_t i1 = i0 + 1;
            uint32_t i2 = i0 + stride;
            uint32_t i3 = i2 + 1;

            // Flipped winding for inside-facing sky dome
            data.indices.push_back(i0);
            data.indices.push_back(i3);
            data.indices.push_back(i1);

            data.indices.push_back(i0);
            data.indices.push_back(i2);
            data.indices.push_back(i3);
        }
    }

    return data.uploadToGpu();
}

GpuMesh MeshBuilder::createFullscreenQuad() {
    MeshData data;
    addQuad(data,
            {-1.0f, -1.0f, 0.0f},
            { 1.0f, -1.0f, 0.0f},
            { 1.0f,  1.0f, 0.0f},
            {-1.0f,  1.0f, 0.0f},
            {0.0f, 0.0f, 1.0f},
            {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f},
            0xFFFFFFFFu);
    return data.uploadToGpu();
}

}  // namespace psx
