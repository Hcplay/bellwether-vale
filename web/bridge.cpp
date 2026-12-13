#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#include <GLES3/gl3.h>
#include <fstream>
#include <iterator>
#include "Engine.h"

namespace {
psx::Engine engine;
AAssetManager assets;
float hud[psx::kHudFloatCount]{};
float resume[psx::Engine::kResumeSize]{};
EMSCRIPTEN_WEBGL_CONTEXT_HANDLE context = 0;
}

extern "C" {
EMSCRIPTEN_KEEPALIVE int vale_start(unsigned save, unsigned seed) {
    EmscriptenWebGLContextAttributes options;
    emscripten_webgl_init_context_attributes(&options);
    options.majorVersion = 2;
    options.alpha = false;
    options.antialias = false;
    if (!context) context = emscripten_webgl_create_context("#game", &options);
    if (context <= 0 || emscripten_webgl_make_context_current(context) != EMSCRIPTEN_RESULT_SUCCESS) return 0;
    std::ifstream config("/game/game_config.json");
    const std::string json{std::istreambuf_iterator<char>(config), std::istreambuf_iterator<char>()};
    engine.setRoute(seed);
    engine.init(&assets, json, save);
    engine.onSurfaceCreated();
    return engine.graphicsReady() && glGetError() == GL_NO_ERROR;
}

EMSCRIPTEN_KEEPALIVE void vale_resize(int width, int height) {
    engine.onSurfaceChanged(width, height);
}

EMSCRIPTEN_KEEPALIVE unsigned vale_step(float dt, float x, float y, float dx, float dy, unsigned keys) {
    psx::PlayerInputState input;
    input.moveX = x;
    input.moveY = y;
    input.lookDeltaX = dx;
    input.lookDeltaY = dy;
    input.attackPressed = keys & 1;
    input.parryHeld = keys & 2;
    input.sprintHeld = keys & 4;
    input.jumpPressed = keys & 8;
    input.dodgePressed = keys & 16;
    input.flaskPressed = keys & 32;
    input.interactPressed = keys & 64;
    input.pulsePressed = keys & 128;
    engine.setInput(input);
    return engine.stepAndRender(dt, hud);
}

EMSCRIPTEN_KEEPALIVE const float* vale_hud() { return hud; }
EMSCRIPTEN_KEEPALIVE void vale_preview() {
    engine.setPaused(true);
    engine.stepAndRender(0.0f, hud);
    engine.setPaused(false);
}
EMSCRIPTEN_KEEPALIVE float* vale_resume_buffer() { return resume; }
EMSCRIPTEN_KEEPALIVE int vale_capture_resume() { return engine.captureResume(resume); }
EMSCRIPTEN_KEEPALIVE void vale_restore_resume(int position) { engine.restoreResume(resume, position != 0); }
EMSCRIPTEN_KEEPALIVE void vale_retreat() { engine.retreatToRefuge(); }
EMSCRIPTEN_KEEPALIVE void vale_reset() { engine.resetGame(); }
EMSCRIPTEN_KEEPALIVE void vale_settings(int resolution, int snap, int dither, float fov, int difficulty, int reduced) {
    engine.setComfort(difficulty, reduced);
    engine.setPsxPreset(resolution);
    engine.setPsxOptions(snap, dither, fov);
}
}
