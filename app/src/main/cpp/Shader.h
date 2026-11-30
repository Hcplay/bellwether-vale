#pragma once

#include <GLES3/gl3.h>
#include <android/asset_manager.h>

#include <string>
#include <unordered_map>

#include "GameTypes.h"

namespace psx {

/**
 * RAII OpenGL ES 3.0 shader program wrapper with AAssetManager loading
 * and cached uniform location lookups for zero-allocation hot-path rendering.
 */
class Shader {
public:
    Shader() = default;
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    Shader(Shader&& other) noexcept;
    Shader& operator=(Shader&& other) noexcept;

    bool loadFromAssets(AAssetManager* assetManager,
                        const char* vertAssetPath,
                        const char* fragAssetPath);
    bool loadFromSource(const char* vertSrc,
                        const char* fragSrc,
                        const char* debugName = "shader");
    void destroy();

    void use() const;
    bool isValid() const { return program_ != 0; }
    GLuint programId() const { return program_; }

    GLint getUniformLocation(const char* name) const;

    void setInt(GLint loc, int value) const;
    void setFloat(GLint loc, float value) const;
    void setVec2(GLint loc, const Vec2& v) const;
    void setVec3(GLint loc, const Vec3& v) const;
    void setVec4(GLint loc, const Vec4& v) const;
    void setMat4(GLint loc, const Mat4& m) const;

    void setInt(const char* name, int value) const;
    void setFloat(const char* name, float value) const;
    void setVec2(const char* name, const Vec2& v) const;
    void setVec3(const char* name, const Vec3& v) const;
    void setVec4(const char* name, const Vec4& v) const;
    void setMat4(const char* name, const Mat4& m) const;

private:
    static bool readAssetText(AAssetManager* assetManager,
                              const char* assetPath,
                              std::string& outText);
    static GLuint compileStage(GLenum stageType,
                               const char* source,
                               const char* debugName);

    GLuint program_ = 0;
    mutable std::unordered_map<std::string, GLint> uniformCache_;
};

}  // namespace psx
