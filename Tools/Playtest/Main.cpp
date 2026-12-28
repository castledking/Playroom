#include "Renderer.h"
#include "Sandbox.h"
#include <SDL.h>
#include <SDL_opengl.h>
#include <SDL_ttf.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
namespace fs = std::filesystem;

void persist(play::Sandbox& sandbox, bool save) {
    const fs::path folder = "Saved/Playtest";
    const std::string slot = std::to_string(sandbox.slot());
    const auto path = folder / ("layout-" + slot + ".bin");
    std::error_code error;
    if (save) {
        fs::create_directories(folder, error);
        const auto bytes = sandbox.save();
        const auto temporary = path.string() + ".tmp";
        std::ofstream file(temporary, std::ios::binary);
        file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        file.close();
        if (file && !bytes.empty()) {
            fs::rename(temporary, path, error);
            if (!error) {
                sandbox.notice("Saved layout " + slot);
                return;
            }
        }
        sandbox.notice("Could not save layout " + slot);
    } else {
        const auto size = fs::file_size(path, error);
        if (error || size > 64 * 1024 * 1024) {
            sandbox.notice(error ? "No save in slot " + slot : "Layout file too large");
            return;
        }
        std::ifstream file(path, std::ios::binary);
        std::vector<uint8_t> bytes(size);
        bool loaded = file.read(reinterpret_cast<char*>(bytes.data()), size) && sandbox.load(bytes);
        sandbox.notice(loaded ? "Loaded layout " + slot : "Could not read layout " + slot);
    }
}

std::string keyName(SDL_Keycode key) {
    if ((key >= SDLK_a && key <= SDLK_z) || (key >= SDLK_0 && key <= SDLK_9)) {
        return std::string(1, char(key));
    }
    switch (key) {
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        return "enter";
    case SDLK_KP_MINUS:
    case SDLK_MINUS:
        return "minus";
    case SDLK_KP_PLUS:
    case SDLK_PLUS:
    case SDLK_EQUALS:
        return "plus";
    case SDLK_PAGEUP:
        return "pageup";
    case SDLK_PAGEDOWN:
        return "pagedown";
    case SDLK_LEFTBRACKET:
        return "leftbracket";
    case SDLK_RIGHTBRACKET:
        return "rightbracket";
    case SDLK_COMMA:
        return "comma";
    case SDLK_PERIOD:
        return "period";
    case SDLK_SLASH:
        return "slash";
    default: {
        std::string name = SDL_GetKeyName(key);
        for (auto& c : name) {
            c = char(SDL_tolower(c));
        }
        return name;
    }
    }
}

void press(play::Sandbox& sandbox, const std::string& key, bool ctrl = false, bool shift = false) {
    if (key == "f5" || key == "f9") {
        persist(sandbox, key == "f5");
    } else if (!key.empty()) {
        sandbox.press(key, ctrl, shift);
    }
}

void render(play::Sandbox& sandbox, Renderer& renderer, SDL_Window* window, const std::string& path = {}) {
    int w, h;
    SDL_GL_GetDrawableSize(window, &w, &h);
    if (w <= 0 || h <= 0) {
        if (!path.empty()) {
            throw std::runtime_error("Cannot capture an empty framebuffer");
        }
        return;
    }
    renderer.draw(sandbox.frame(double(w) / h), w, h);
    if (!path.empty()) {
        std::vector<char> pixels(3 * w * h);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
        if (glGetError() != GL_NO_ERROR) {
            throw std::runtime_error("OpenGL rendering failed");
        }
        std::ofstream output(path, std::ios::binary);
        output << "P6\n" << w << " " << h << "\n255\n";
        for (int row = h - 1; row >= 0; --row) {
            output.write(pixels.data() + row * 3 * w, 3 * w);
        }
        output.close();
        if (!output) {
            throw std::runtime_error("Cannot write " + path);
        }
    }
    SDL_GL_SwapWindow(window);
}

// The scripted path uses exactly the same input, simulation and drawing as a live session.
void script(play::Sandbox& sandbox, Renderer& renderer, SDL_Window* window, const char* path) {
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("Cannot read script");
    }
    std::string line;
    while (std::getline(input, line)) {
        if (line.ends_with('\r')) {
            line.pop_back();
        }
        std::istringstream fields(line);
        std::string cmd, arg, mod;
        if (!(fields >> cmd) || cmd.front() == '#') {
            continue;
        }
        double a = 0, b = 0;
        if (cmd == "press" && fields >> arg) {
            fields >> mod;
            press(sandbox, arg, mod == "ctrl", mod == "shift");
        } else if (cmd == "look" && fields >> a >> b) {
            sandbox.look(a, b);
        } else if ((cmd == "wait" || cmd == "move") && fields >> a && a >= 0 && a <= 3600) {
            play::Motion m;
            if (cmd == "move" && !(fields >> m.forward >> m.right >> m.up)) {
                throw std::runtime_error("Expected move SECONDS FORWARD RIGHT UP");
            }
            for (; a > 0; a -= 1. / 60) {
                sandbox.tick(std::min(a, 1. / 60), m);
            }
        } else if (cmd == "capture" && fields >> arg) {
            render(sandbox, renderer, window, arg);
        } else if (cmd == "expect" && std::getline(fields >> std::ws, arg)) {
            const auto frame = sandbox.frame(16. / 9.);
            if (std::none_of(frame.hud.begin(), frame.hud.end(),
                             [&](const play::Ink& ink) { return ink.text.find(arg) != std::string::npos; })) {
                throw std::runtime_error("HUD did not show: " + arg);
            }
        } else {
            throw std::runtime_error("Invalid script command: " + line);
        }
    }
}

void live(play::Sandbox& sandbox, Renderer& renderer, SDL_Window* window) {
    auto last = SDL_GetPerformanceCounter();
    bool focused = true;
    auto syncCapture = [&] {
        const SDL_bool relative = focused && !sandbox.menuOpen() ? SDL_TRUE : SDL_FALSE;
        if (SDL_GetRelativeMouseMode() != relative) {
            SDL_SetRelativeMouseMode(relative);
        }
    };
    auto pointer = [&](int x, int y, bool click) {
        // Mouse events use window coordinates, while the HUD uses drawable pixels.
        int w, h, pixelsX, pixelsY;
        SDL_GetWindowSize(window, &w, &h);
        SDL_GL_GetDrawableSize(window, &pixelsX, &pixelsY);
        if (w > 0 && h > 0 && pixelsX > 0 && pixelsY > 0) {
            sandbox.pointer(double(x) / w, double(y) / h, double(pixelsX) / pixelsY, click);
        }
    };
    syncCapture();
    while (true) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            const Uint16 mods = SDL_GetModState();
            switch (event.type) {
            case SDL_QUIT:
                return;
            case SDL_WINDOWEVENT:
                if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                    focused = false;
                }
                if (event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) {
                    focused = true;
                }
                break;
            case SDL_KEYDOWN:
                if (event.key.repeat && !sandbox.typing()) {
                    break;
                }
                if (event.key.keysym.sym == SDLK_F10) {
                    return;
                }
                if (event.key.keysym.sym == SDLK_F11) {
                    const bool fullscreen = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN;
                    SDL_SetWindowFullscreen(window, fullscreen ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                } else {
                    press(sandbox, keyName(event.key.keysym.sym), mods & KMOD_CTRL, mods & KMOD_SHIFT);
                }
                break;
            case SDL_MOUSEMOTION:
                if (focused && (event.motion.xrel || event.motion.yrel)) {
                    if (sandbox.menuOpen()) {
                        pointer(event.motion.x, event.motion.y, false);
                    } else {
                        const double sensitivity = mods & KMOD_SHIFT ? .045 : .115;
                        sandbox.look(event.motion.xrel * sensitivity, -event.motion.yrel * sensitivity);
                    }
                }
                break;
            case SDL_MOUSEBUTTONDOWN:
                if (!focused) {
                    break;
                }
                if (sandbox.menuOpen() && event.button.button == SDL_BUTTON_LEFT) {
                    pointer(event.button.x, event.button.y, true);
                } else if (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT) {
                    press(sandbox, event.button.button == SDL_BUTTON_LEFT ? "lmb" : "rmb", mods & KMOD_CTRL,
                          mods & KMOD_SHIFT);
                }
                break;
            case SDL_MOUSEWHEEL: {
                int dy = event.wheel.y * (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1);
                for (int n = 0; n < std::abs(dy); ++n) {
                    press(sandbox, dy > 0 ? "wheelup" : "wheeldown", mods & KMOD_CTRL, mods & KMOD_SHIFT);
                }
                break;
            }
            }
            syncCapture();
        }
        auto now = SDL_GetPerformanceCounter();
        const double dt = double(now - last) / SDL_GetPerformanceFrequency();
        last = now;
        if (!focused) {
            SDL_Delay(50);
            continue;
        }
        const auto* keys = SDL_GetKeyboardState(nullptr);
        const auto mods = SDL_GetModState();
        play::Motion m;
        m.forward = keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S];
        m.right = keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A];
        m.up = keys[SDL_SCANCODE_SPACE] - bool(mods & KMOD_CTRL);
        m.fast = mods & KMOD_ALT;
        m.precise = mods & KMOD_SHIFT;
        sandbox.tick(std::min(dt, .1), sandbox.menuOpen() ? play::Motion{} : m);
        render(sandbox, renderer, window);
    }
}
} // namespace

int main(int argc, char** argv) {
    const bool smoke = argc == 3 && std::string(argv[1]) == "--smoke";
    const bool runScript = argc == 3 && std::string(argv[1]) == "--script";
    if (argc != 1 && !runScript && !smoke) {
        std::cerr << "Usage: playtest [--smoke output.ppm | --script commands.txt]\n";
        return 2;
    }
    try {
        if (SDL_Init(SDL_INIT_VIDEO)) {
            throw std::runtime_error(SDL_GetError());
        }
        if (TTF_Init()) {
            throw std::runtime_error(TTF_GetError());
        }
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        const auto flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI |
                           (argc > 1 ? SDL_WINDOW_HIDDEN : SDL_WINDOW_SHOWN);
        int width = 2560, height = 1440;
        SDL_Rect bounds{};
        if (argc == 1 && SDL_GetDisplayUsableBounds(0, &bounds) == 0) {
            const auto scale = std::min({1., bounds.w * .94 / width, bounds.h * .94 / height});
            width = int(width * scale);
            height = int(height * scale);
        }
        auto makeWindow = [&] {
            return SDL_CreateWindow("Playroom   /   C++ playtest     F10 quit", SDL_WINDOWPOS_CENTERED,
                                    SDL_WINDOWPOS_CENTERED, width, height, flags);
        };
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
        auto* window = makeWindow();
        if (!window) {
            SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
            SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
            window = makeWindow();
        }
        if (!window) {
            throw std::runtime_error(SDL_GetError());
        }
        auto context = SDL_GL_CreateContext(window);
        if (!context) {
            throw std::runtime_error(SDL_GetError());
        }
        SDL_GL_SetSwapInterval(argc > 1 ? 0 : 1);
        {
            auto room = play::makeRoom();
            Renderer renderer(room);
            play::Sandbox sandbox(std::move(room));
            if (smoke) {
                render(sandbox, renderer, window, argv[2]);
            } else if (runScript) {
                script(sandbox, renderer, window, argv[2]);
            } else {
                live(sandbox, renderer, window);
            }
        }
        SDL_GL_DeleteContext(context);
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
    } catch (const std::exception& e) {
        std::cerr << "playtest: " << e.what() << "\n";
        return 1;
    }
}
