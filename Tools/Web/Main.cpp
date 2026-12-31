#include "Renderer.h"
#include "Sandbox.h"
#include <emscripten/emscripten.h>
#include <emscripten/html5_webgl.h>
#include <exception>

namespace {
std::unique_ptr<play::Sandbox> game;
std::unique_ptr<Renderer> renderer;
play::Frame frame;
} // namespace

extern "C" {
// The only layout input is the published tour. No save slots or storage backend.
EMSCRIPTEN_KEEPALIVE const char* pr_start(const uint8_t* bytes, int length) {
    EmscriptenWebGLContextAttributes options;
    emscripten_webgl_init_context_attributes(&options);
    options.majorVersion = 2;
    options.alpha = false;
    options.depth = true;
    options.antialias = true;
    const auto context = emscripten_webgl_create_context("#canvas", &options);
    if (context <= 0 || emscripten_webgl_make_context_current(context) != EMSCRIPTEN_RESULT_SUCCESS) {
        return "This browser needs WebGL 2. Try enabling hardware acceleration and reload.";
    }
    try {
        auto room = play::makeRoom();
        game = std::make_unique<play::Sandbox>(room);
        game->setSessionOnly(true);
        if (!game->load(std::vector<uint8_t>(bytes, bytes + length))) {
            return "The Grand Tour layout could not be opened.";
        }
        game->enterBuildView({{513, 335, 125}, 101, -24, 86});
        game->notice("Grand Tour     /     B  walk     H  controls");
        renderer = std::make_unique<Renderer>(room);
        frame = {};
        return nullptr;
    } catch (const std::exception& error) {
        emscripten_log(EM_LOG_ERROR, "%s", error.what());
        return "The room could not be rendered on this device.";
    }
}

EMSCRIPTEN_KEEPALIVE void pr_draw(double dt, int width, int height, double forward, double right, double up,
                                  int fast, int precise, int showHud) {
    game->tick(dt, {forward, right, up, bool(fast), bool(precise)});
    game->updateFrame(frame, double(width) / height);
    if (!showHud) {
        frame.hud.clear();
    }
    renderer->draw(frame, width, height);
}

EMSCRIPTEN_KEEPALIVE void pr_press(const char* key, int ctrl, int shift) {
    game->press(key, ctrl, shift);
}

EMSCRIPTEN_KEEPALIVE void pr_look(double x, double y) {
    game->look(x, y);
}

EMSCRIPTEN_KEEPALIVE void pr_pointer(double x, double y, double aspect, int click) {
    game->pointer(x, y, aspect, click);
}

EMSCRIPTEN_KEEPALIVE int pr_state() {
    return (game->menuOpen() ? 1 : 0) | (game->typing() ? 2 : 0) | (game->canPause() ? 4 : 0);
}
}
