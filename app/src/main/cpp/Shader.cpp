#include "Shader.h"

#include <android/log.h>

#include <utility>
#include <vector>

namespace psx {

namespace {
constexpr const char* kLogTag = "DarkFantasyPSX";
}

Shader::~Shader() {
    destroy();
}

Shader::Shader(Shader&& other) noexcept
    : program_(other.program_),
      uniformCache_(std::move(other.uniformCache_)) {
    other.program_ = 0;
}

Shader& Shader::operator=(Shader&& other) noexcept {
    if (this != &other) {
        destroy();
        program_ = other.program_;
        uniformCache_ = std::move(other.uniformCache_);
        other.program_ = 0;
    }
    return *this;
}

void Shader::destroy() {
    if (program_ != 0) {
        glDeleteProgram(program_);
        program_ = 0;
    }
    uniformCache_.clear();
}

bool Shader::readAssetText(AAssetManager* assetManager,
                           const char* assetPath,
                           std::string& outText) {
    if (!assetManager || !assetPath) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "Shader::readAssetText invalid arguments");
        return false;
    }

    AAsset* asset = AAssetManager_open(assetManager, assetPath, AASSET_MODE_BUFFER);
    if (!asset) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "Failed to open shader asset: %s", assetPath);
        return false;
    }

    const off_t length = AAsset_getLength(asset);
    if (length <= 0) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "Empty shader asset: %s", assetPath);
        AAsset_close(asset);
        return false;
    }

    outText.resize(static_cast<size_t>(length));
    const int bytesRead = AAsset_read(asset, outText.data(), static_cast<size_t>(length));
    AAsset_close(asset);

    if (bytesRead != length) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "Short read on shader asset %s (%d / %ld)",
                            assetPath, bytesRead, static_cast<long>(length));
        outText.clear();
        return false;
    }

    return true;
}

GLuint Shader::compileStage(GLenum stageType,
                            const char* source,
                            const char* debugName) {
    GLuint shader = glCreateShader(stageType);
    if (shader == 0) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "glCreateShader failed for %s", debugName);
        return 0;
    }

    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled != GL_TRUE) {
        GLint logLen = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLen);
        std::vector<char> logBuf(static_cast<size_t>(logLen > 1 ? logLen : 1), '\0');
        if (logLen > 1) {
            glGetShaderInfoLog(shader, logLen, nullptr, logBuf.data());
        }
        const char* stageStr = (stageType == GL_VERTEX_SHADER) ? "VERT" : "FRAG";
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "[%s %s] compile error:\n%s",
                            debugName, stageStr, logBuf.data());
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

bool Shader::loadFromAssets(AAssetManager* assetManager,
                            const char* vertAssetPath,
                            const char* fragAssetPath) {
    std::string vertSrc;
    std::string fragSrc;
    if (!readAssetText(assetManager, vertAssetPath, vertSrc) ||
        !readAssetText(assetManager, fragAssetPath, fragSrc)) {
        return false;
    }

    return loadFromSource(vertSrc.c_str(), fragSrc.c_str(), vertAssetPath);
}

bool Shader::loadFromSource(const char* vertSrc,
                            const char* fragSrc,
                            const char* debugName) {
    destroy();
    if (!vertSrc || !fragSrc) {
        return false;
    }

    const char* name = debugName ? debugName : "shader";
    GLuint vs = compileStage(GL_VERTEX_SHADER, vertSrc, name);
    if (vs == 0) {
        return false;
    }

    GLuint fs = compileStage(GL_FRAGMENT_SHADER, fragSrc, name);
    if (fs == 0) {
        glDeleteShader(vs);
        return false;
    }

    GLuint prog = glCreateProgram();
    if (prog == 0) {
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "glCreateProgram failed for %s", name);
        glDeleteShader(vs);
        glDeleteShader(fs);
        return false;
    }

    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);

    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint linked = GL_FALSE;
    glGetProgramiv(prog, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        GLint logLen = 0;
        glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &logLen);
        std::vector<char> logBuf(static_cast<size_t>(logLen > 1 ? logLen : 1), '\0');
        if (logLen > 1) {
            glGetProgramInfoLog(prog, logLen, nullptr, logBuf.data());
        }
        __android_log_print(ANDROID_LOG_ERROR, kLogTag,
                            "[%s] link error:\n%s", name, logBuf.data());
        glDeleteProgram(prog);
        return false;
    }

    program_ = prog;
    __android_log_print(ANDROID_LOG_INFO, kLogTag,
                        "Compiled & linked shader program '%s' (id=%u)", name, program_);
    return true;
}

void Shader::use() const {
    glUseProgram(program_);
}

GLint Shader::getUniformLocation(const char* name) const {
    if (program_ == 0 || !name) {
        return -1;
    }
    auto it = uniformCache_.find(name);
    if (it != uniformCache_.end()) {
        return it->second;
    }
    GLint loc = glGetUniformLocation(program_, name);
    uniformCache_.emplace(name, loc);
    return loc;
}

void Shader::setInt(GLint loc, int value) const {
    if (loc >= 0) glUniform1i(loc, value);
}

void Shader::setFloat(GLint loc, float value) const {
    if (loc >= 0) glUniform1f(loc, value);
}

void Shader::setVec2(GLint loc, const Vec2& v) const {
    if (loc >= 0) glUniform2f(loc, v.x, v.y);
}

void Shader::setVec3(GLint loc, const Vec3& v) const {
    if (loc >= 0) glUniform3f(loc, v.x, v.y, v.z);
}

void Shader::setVec4(GLint loc, const Vec4& v) const {
    if (loc >= 0) glUniform4f(loc, v.x, v.y, v.z, v.w);
}

void Shader::setMat4(GLint loc, const Mat4& m) const {
    if (loc >= 0) glUniformMatrix4fv(loc, 1, GL_FALSE, m.m);
}

void Shader::setInt(const char* name, int value) const {
    setInt(getUniformLocation(name), value);
}

void Shader::setFloat(const char* name, float value) const {
    setFloat(getUniformLocation(name), value);
}

void Shader::setVec2(const char* name, const Vec2& v) const {
    setVec2(getUniformLocation(name), v);
}

void Shader::setVec3(const char* name, const Vec3& v) const {
    setVec3(getUniformLocation(name), v);
}

void Shader::setVec4(const char* name, const Vec4& v) const {
    setVec4(getUniformLocation(name), v);
}

void Shader::setMat4(const char* name, const Mat4& m) const {
    setMat4(getUniformLocation(name), m);
}

}  // namespace psx
