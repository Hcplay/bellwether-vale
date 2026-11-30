#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <jni.h>

#include <memory>
#include <mutex>
#include <string>

#include "Engine.h"
#include "GameTypes.h"

namespace {

std::mutex gEngineMutex;
std::unique_ptr<psx::Engine> gEngine;
jobject gAssetManagerRef = nullptr;

psx::Engine& getOrCreateEngineLocked() {
    if (!gEngine) {
        gEngine = std::make_unique<psx::Engine>();
    }
    return *gEngine;
}

}  // namespace

extern "C" {

JNIEXPORT void JNICALL
Java_com_darkfantasy_psx_NativeBridge_nativeInit(JNIEnv* env,
                                                 jobject /*thiz*/,
                                                 jobject assetManager,
                                                 jstring configJson,
                                                 jint campaignSave) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    if (gAssetManagerRef != nullptr) {
        env->DeleteGlobalRef(gAssetManagerRef);
        gAssetManagerRef = nullptr;
    }

    AAssetManager* mgr = nullptr;
    if (assetManager != nullptr) {
        gAssetManagerRef = env->NewGlobalRef(assetManager);
        mgr = AAssetManager_fromJava(env, gAssetManagerRef);
    }

    std::string jsonStr;
    if (configJson != nullptr) {
        const char* utf = env->GetStringUTFChars(configJson, nullptr);
        if (utf != nullptr) {
            jsonStr.assign(utf);
            env->ReleaseStringUTFChars(configJson, utf);
        }
    }

    getOrCreateEngineLocked().init(mgr, jsonStr, static_cast<uint32_t>(campaignSave));
}

JNIEXPORT void JNICALL
Java_com_darkfantasy_psx_NativeBridge_nativeOnSurfaceCreated(JNIEnv* /*env*/, jobject /*thiz*/) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    getOrCreateEngineLocked().onSurfaceCreated();
}

JNIEXPORT void JNICALL
Java_com_darkfantasy_psx_NativeBridge_nativeOnSurfaceChanged(JNIEnv* /*env*/,
                                                             jobject /*thiz*/,
                                                             jint width,
                                                             jint height) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    getOrCreateEngineLocked().onSurfaceChanged(static_cast<int>(width), static_cast<int>(height));
}

JNIEXPORT void JNICALL
Java_com_darkfantasy_psx_NativeBridge_nativeSetInput(JNIEnv* /*env*/,
                                                     jobject /*thiz*/,
                                                     jfloat moveX,
                                                     jfloat moveY,
                                                     jfloat lookDeltaX,
                                                     jfloat lookDeltaY,
                                                     jboolean attackPressed,
                                                     jboolean parryHeld,
                                                     jboolean sprintHeld,
                                                     jboolean jumpPressed,
                                                     jboolean dodgePressed,
                                                     jboolean flaskPressed,
                                                     jboolean interactPressed) {
    psx::PlayerInputState input;
    input.moveX = static_cast<float>(moveX);
    input.moveY = static_cast<float>(moveY);
    input.lookDeltaX = static_cast<float>(lookDeltaX);
    input.lookDeltaY = static_cast<float>(lookDeltaY);
    input.attackPressed = (attackPressed == JNI_TRUE);
    input.parryHeld = (parryHeld == JNI_TRUE);
    input.sprintHeld = (sprintHeld == JNI_TRUE);
    input.jumpPressed = (jumpPressed == JNI_TRUE);
    input.dodgePressed = (dodgePressed == JNI_TRUE);
    input.flaskPressed = (flaskPressed == JNI_TRUE);
    input.interactPressed = (interactPressed == JNI_TRUE);
    std::lock_guard<std::mutex> lock(gEngineMutex);
    getOrCreateEngineLocked().setInput(input);
}

JNIEXPORT jint JNICALL
Java_com_darkfantasy_psx_NativeBridge_nativeStepAndRender(JNIEnv* env,
                                                          jobject /*thiz*/,
                                                          jfloat dtSec,
                                                          jfloatArray hudOut) {
    float hudBuf[psx::kHudFloatCount] = {};
    int32_t audioFlags = psx::AUDIO_NONE;
    {
        std::lock_guard<std::mutex> lock(gEngineMutex);
        if (gEngine) {
            audioFlags = gEngine->stepAndRender(static_cast<float>(dtSec), hudBuf);
        }
    }

    if (hudOut != nullptr) {
        const jsize len = env->GetArrayLength(hudOut);
        const jsize copyCount = (len < psx::kHudFloatCount) ? len : psx::kHudFloatCount;
        if (copyCount > 0) {
            env->SetFloatArrayRegion(hudOut, 0, copyCount, hudBuf);
        }
    }
    return static_cast<jint>(audioFlags);
}

JNIEXPORT void JNICALL
Java_com_darkfantasy_psx_NativeBridge_nativeSetPsxPreset(JNIEnv* /*env*/,
                                                         jobject /*thiz*/,
                                                         jint presetIndex) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    getOrCreateEngineLocked().setPsxPreset(static_cast<int>(presetIndex));
}

JNIEXPORT void JNICALL
Java_com_darkfantasy_psx_NativeBridge_nativeSetPsxOptions(JNIEnv* /*env*/,
                                                          jobject /*thiz*/,
                                                          jboolean vertexSnapEnabled,
                                                          jboolean ditherEnabled,
                                                          jfloat fovDegrees) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    getOrCreateEngineLocked().setPsxOptions(vertexSnapEnabled == JNI_TRUE,
                                            ditherEnabled == JNI_TRUE,
                                            static_cast<float>(fovDegrees));
}

JNIEXPORT void JNICALL
Java_com_darkfantasy_psx_NativeBridge_nativeSetPaused(JNIEnv* /*env*/,
                                                      jobject /*thiz*/,
                                                      jboolean paused) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    getOrCreateEngineLocked().setPaused(paused == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_com_darkfantasy_psx_NativeBridge_nativeResetGame(JNIEnv* /*env*/, jobject /*thiz*/) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    getOrCreateEngineLocked().resetGame();
}

JNIEXPORT void JNICALL
Java_com_darkfantasy_psx_NativeBridge_nativeShutdown(JNIEnv* env, jobject /*thiz*/) {
    std::lock_guard<std::mutex> lock(gEngineMutex);
    if (gEngine) {
        gEngine->shutdown();
        gEngine.reset();
    }
    if (gAssetManagerRef != nullptr) {
        env->DeleteGlobalRef(gAssetManagerRef);
        gAssetManagerRef = nullptr;
    }
}

}  // extern "C"
