#pragma once

#include <GLES3/gl3.h>

#include <cstdint>
#include <vector>

#include "GameTypes.h"

namespace psx {

/**
 * Move-only RAII OpenGL ES 3.0 indexed mesh (VAO + VBO + EBO).
 * Vertex layout matches psx::Vertex (36 bytes):
 *   loc 0: vec3 pos      (offset 0)
 *   loc 1: vec3 normal   (offset 12)
 *   loc 2: vec2 uv       (offset 24)
 *   loc 3: ubyte4 color  (offset 32, normalized)
 */
struct GpuMesh {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    GLsizei indexCount = 0;
    GLenum primitiveMode = GL_TRIANGLES;

    GpuMesh() = default;
    ~GpuMesh();

    GpuMesh(const GpuMesh&) = delete;
    GpuMesh& operator=(const GpuMesh&) = delete;

    GpuMesh(GpuMesh&& other) noexcept;
    GpuMesh& operator=(GpuMesh&& other) noexcept;

    void destroy();
    bool isValid() const { return vao != 0 && indexCount > 0; }
    void draw() const;
};

/**
 * CPU-side mesh accumulator for batching level zones, sculpted limbs,
 * and props into single GpuMesh draw calls.
 */
struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;

    void clear();
    bool empty() const { return vertices.empty() || indices.empty(); }

    void append(const MeshData& other,
                const Mat4& transform = Mat4::identity(),
                uint32_t tintRgba = 0xFFFFFFFFu);

    GpuMesh uploadToGpu() const;
};

/**
 * Static PS1 procedural mesh builders (CCW front faces, right-handed OpenGL).
 */
class MeshBuilder {
public:
    // Low-level quad helper (CCW: v0 -> v1 -> v2 -> v3)
    static void addQuad(MeshData& out,
                        const Vec3& p0, const Vec3& p1,
                        const Vec3& p2, const Vec3& p3,
                        const Vec3& normal,
                        const Vec2& uv0, const Vec2& uv1,
                        const Vec2& uv2, const Vec2& uv3,
                        uint32_t colorRgba = 0xFFFFFFFFu);

    // Axis-aligned box using explicit UV rectangle on every face
    static void addBoxUvRect(MeshData& out,
                             const Vec3& center,
                             const Vec3& halfExtents,
                             const Vec2& uvMin = {0.0f, 0.0f},
                             const Vec2& uvMax = {1.0f, 1.0f},
                             uint32_t colorRgba = 0xFFFFFFFFu);

    // Axis-aligned box with automatic meter-based UV tiling per face
    static void addBoxBounds(MeshData& out,
                             const Vec3& minPt,
                             const Vec3& maxPt,
                             float metersPerTile = 2.0f,
                             uint32_t colorRgba = 0xFFFFFFFFu);

    // Gabled castle parapet merlon (rectangular base + pitched gable roof)
    static void addGabledMerlon(MeshData& out,
                                const Vec3& baseCenter,
                                float widthX,
                                float baseHeight,
                                float gableHeight,
                                float depthZ,
                                float metersPerTile = 1.5f,
                                uint32_t colorRgba = 0xFFFFFFFFu);

    // Gatehouse wall with vaulted semicircular archway passage along Z
    static void addSteppedArchway(MeshData& out,
                                  const Vec3& centerBottom,
                                  float openingWidth,
                                  float jambHeight,
                                  float archRadius,
                                  float depthZ,
                                  float wallWidthTotal,
                                  float wallHeightTotal,
                                  int archSegments = 8,
                                  float metersPerTile = 2.0f,
                                  uint32_t colorRgba = 0xFFFFFFFFu);

    // Faceted stone archway voussoir trim ring (matches arch_stone.tga)
    static void addArchTrimRing(MeshData& out,
                                const Vec3& archSpringCenter,
                                float innerRadius,
                                float outerRadius,
                                float depthZ,
                                int archSegments = 8,
                                float metersPerTile = 1.2f,
                                uint32_t colorRgba = 0xFFFFFFFFu);

    // Discrete stone staircase (treads use top half of stair_stone.tga, risers use bottom half)
    static void addStaircase(MeshData& out,
                             const Vec3& bottomCenter,
                             float widthX,
                             int stepCount,
                             float stepRun,
                             float stepRise,
                             bool ascendTowardPosZ = true,
                             float metersPerTile = 2.0f,
                             uint32_t colorRgba = 0xFFFFFFFFu);

    // Sloped stone stringer railing or diagonal timber scaffold brace
    static void addSlopedBeam(MeshData& out,
                              const Vec3& startBottomCenter,
                              const Vec3& endBottomCenter,
                              float widthX,
                              float heightY,
                              float metersPerTile = 2.0f,
                              uint32_t colorRgba = 0xFFFFFFFFu);

    // Tapered/lathed cylinder along Y (y in [0..height] or [-height/2..+height/2])
    static void addCylinder(MeshData& out,
                            float radiusBottom,
                            float radiusTop,
                            float height,
                            int radialSegments = 10,
                            int heightSegments = 1,
                            bool capped = true,
                            const Vec2& uvMin = {0.0f, 0.0f},
                            const Vec2& uvMax = {1.0f, 1.0f},
                            uint32_t colorRgba = 0xFFFFFFFFu,
                            bool centeredY = false);

    // General surface of revolution along Y from (radius, y) profile points
    static void addLatheProfile(MeshData& out,
                                const std::vector<Vec2>& profileRY,
                                int radialSegments = 10,
                                const Vec2& uvMin = {0.0f, 0.0f},
                                const Vec2& uvMax = {1.0f, 1.0f},
                                uint32_t colorRgba = 0xFFFFFFFFu);

    // Faceted PS1 dome or sphere (for helmet, pauldrons, kneecaps, joints)
    static void addDome(MeshData& out,
                        float radius,
                        int rings = 6,
                        int sectors = 12,
                        bool fullSphere = false,
                        const Vec2& uvMin = {0.0f, 0.0f},
                        const Vec2& uvMax = {1.0f, 1.0f},
                        uint32_t colorRgba = 0xFFFFFFFFu);

    // Crossed double-sided foliage cards for alpha-cutout leaves
    static void addCrossedFoliageCard(MeshData& out,
                                      const Vec3& center,
                                      float width,
                                      float height,
                                      int cardCount = 2,
                                      uint32_t colorRgba = 0xFFFFFFFFu);

    // Inside-facing spherical sky dome centered at origin
    static GpuMesh createSkyDome(float radius = 180.0f,
                                 int rings = 12,
                                 int sectors = 24);

    // Clip-space [-1, 1] quad for post-process Bayer blit
    static GpuMesh createFullscreenQuad();
};

}  // namespace psx
