#include "GameMenu.h"
#include "Renderer.h"
#include "Sandbox.h"
#include <SDL.h>
#ifdef __APPLE__
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl3.h>
#else
#include <SDL_opengl.h>
#endif
#include <SDL_ttf.h>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
namespace fs = std::filesystem;

using Command = play::MenuCommand;
using Bytes = std::vector<uint8_t>;

fs::path sdlPath(char* value) {
    if (!value) {
        throw std::runtime_error(SDL_GetError());
    }
    const fs::path result(std::u8string(value, value + SDL_strlen(value)));
    SDL_free(value);
    return result;
}

fs::path saveFolder([[maybe_unused]] bool scripted) {
#if defined(_WIN32) || defined(__APPLE__)
    if (!scripted) {
        return sdlPath(SDL_GetPrefPath("Playroom", "PlayroomPreview"));
    }
#endif
    return "Saved/Playtest";
}

Bytes readLayout(const fs::path& path) {
    std::error_code error;
    const auto size = fs::file_size(path, error);
    if (error || !size || size > 64 * 1024 * 1024) {
        return {};
    }
    Bytes bytes(size);
    std::ifstream file(path, std::ios::binary);
    if (!file.read(reinterpret_cast<char*>(bytes.data()), size)) {
        return {};
    }
    return bytes;
}

bool writeLayout(const fs::path& path, const Bytes& bytes) {
    std::error_code error;
    fs::create_directories(path.parent_path(), error);
    if (error || bytes.empty()) {
        return false;
    }
    auto temporary = path;
    temporary += ".tmp";
    std::ofstream file(temporary, std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    file.close();
    if (file) {
        fs::rename(temporary, path, error);
        if (!error) {
            return true;
        }
    }
    fs::remove(temporary, error);
    return false;
}

bool writeAutosave(const fs::path& path, const Bytes& bytes, const play::SlotInfo& latest) {
    if (!writeLayout(path, bytes)) {
        return false;
    }
    if (latest.occupied) {
        // Quick successive saves can share a timestamp. Try a small increment
        // first, then account for filesystems with two-second precision.
        using Time = fs::file_time_type;
        const Time previous{Time::duration{latest.ticks}};
        std::error_code error;
        for (auto step : {std::chrono::milliseconds(1), std::chrono::milliseconds(2000)}) {
            if (fs::last_write_time(path, error) > previous || error || previous > Time::max() - step) {
                break;
            }
            fs::last_write_time(path, previous + step, error);
            if (error) {
                break;
            }
        }
        if (error) {
            std::cerr << "Could not order the new autosave: " << error.message() << "\n";
        }
    }
    return true;
}

play::SlotInfo slotInfo(const fs::path& path, bool automatic = false) {
    std::error_code error;
    const auto stamp = fs::last_write_time(path, error);
    if (error) {
        return {};
    }
    play::SlotInfo entry;
    entry.occupied = true;
    entry.ticks = static_cast<int64_t>(stamp.time_since_epoch().count());
    entry.stamp = automatic ? "Autosave" : "Saved layout";
    using Clock = std::chrono::system_clock;
    const auto age = fs::file_time_type::clock::now() - stamp;
    const auto when = Clock::to_time_t(Clock::now() - std::chrono::duration_cast<Clock::duration>(age));
    char text[32];
    const auto format = automatic ? "%Y-%m-%d  %H:%M:%S UTC" : "%Y-%m-%d  %H:%M UTC";
    if (const auto* utc = std::gmtime(&when); utc && std::strftime(text, sizeof text, format, utc)) {
        entry.stamp = text;
    }
    return entry;
}

// Host only the file, input and presentation work. The menu and simulation
// are the same ones used by the Unreal pawn.
struct Session {
    play::Sandbox sandbox;
    play::GameMenu menu;
    play::Autosave autosave;
    fs::path folder;
    Bytes initial, tour, city;
    bool scripted;
    bool quit = false;

    Session(play::Room room, fs::path saves, bool scriptMode = false)
        : sandbox(std::move(room)), folder(std::move(saves)), scripted(scriptMode) {}

    fs::path file(int slot) const { return folder / ("layout-" + std::to_string(slot) + ".bin"); }

    fs::path autoFile(int slot, int index) const {
        return folder / "Autosaves" /
               ("layout-" + std::to_string(slot) + "-" + std::to_string(index + 1) + ".bin");
    }

    play::AutosaveReader autosaveReader() const {
        return [this](int slot, int index) { return slotInfo(autoFile(slot, index), true); };
    }

    void refreshSlots() {
        if (folder.empty()) {
            return;
        }
        for (int i = 0; i < int(menu.slots.size()); ++i) {
            menu.slots[i] = slotInfo(file(i + 1));
        }
        menu.autosaves = play::recentAutosaves(autosaveReader());
    }

    void capture() {
        const bool ok = autosave.capture(sandbox, [&](int slot, const Bytes& bytes) {
            return play::rotateAutosaves(
                slot, autosaveReader(),
                [&](int index, const play::SlotInfo& latest) {
                    return writeAutosave(autoFile(slot, index), bytes, latest);
                },
                [this](int oldSlot, int index) {
                    std::error_code error;
                    fs::remove(autoFile(oldSlot, index), error);
                    if (error) {
                        std::cerr << "Could not remove autosave " << index + 1 << " for slot " << oldSlot << ": "
                                  << error.message() << "\n";
                    }
                });
        });
        if (!ok) {
            sandbox.notice("Could not write autosave.");
            std::cerr << "Could not write autosave for slot " << autosave.slot() << ".\n";
        }
    }

    void title() {
        autosave.stop();
        if (initial.empty()) {
            initial = sandbox.save();
            const auto base = sdlPath(SDL_GetBasePath());
            tour = readLayout(base / "GrandTour.bin");
            city = readLayout(base / "CityExpress.bin");
            menu.cityAvailable = !city.empty();
        }
        refreshSlots();
        menu.tourAvailable = !tour.empty() && sandbox.load(tour);
        if (!menu.tourAvailable) {
            sandbox.load(initial);
        }
        menu.show(true, menu.firstEmpty());
    }

    bool menuOpen() const { return menu.open() || sandbox.menuOpen(); }

    void apply(Command command) {
        switch (command) {
        case Command::None:
            return;
        case Command::NewRoom:
        case Command::Tour:
        case Command::CityExpress:
            if (!menu.start(sandbox, command, initial, tour, city)) {
                return;
            }
            break;
        case Command::Save: {
            const int slot = menu.slot();
            if (folder.empty() || !writeLayout(file(slot), sandbox.save())) {
                menu.error = "Could not save this layout.";
                sandbox.notice(menu.error);
                return;
            }
            sandbox.setSlot(slot);
            sandbox.notice("Saved layout " + std::to_string(slot));
            break;
        }
        case Command::Load:
        case Command::RestoreAuto: {
            const int slot = menu.slot();
            const bool restore = command == Command::RestoreAuto;
            const auto path = restore ? autoFile(slot, menu.autoIndex()) : file(slot);
            if (folder.empty() || !sandbox.load(readLayout(path))) {
                menu.error = restore ? "Cannot open this autosave. Try another version."
                                     : "No readable layout in this slot.";
                sandbox.notice(menu.error);
                return;
            }
            sandbox.setSlot(slot);
            sandbox.notice((restore ? "Restored autosave for slot " : "Loaded layout ") + std::to_string(slot));
            break;
        }
        case Command::Controls:
            sandbox.press("h");
            return;
        case Command::Title:
            title();
            return;
        case Command::Quit:
            quit = true;
            return;
        case Command::Resume:
            break;
        }
        if (command != Command::Resume && !scripted && !folder.empty()) {
            autosave.start(sandbox);
        }
        menu.close();
    }

    void press(const std::string& key, bool ctrl = false, bool shift = false) {
        if (sandbox.menuOpen()) {
            sandbox.press(key, ctrl, shift);
        } else if (menu.open()) {
            apply(menu.press(key));
        } else if (key == "escape" && sandbox.canPause()) {
            capture();
            refreshSlots();
            menu.show(false, sandbox.slot());
        } else if (key == "f5" || key == "f9") {
            // Walkthroughs use their own working directory and expect F9 to
            // restore immediately, without interactive confirmation.
            if (!scripted) {
                if (key == "f9") {
                    capture();
                }
                refreshSlots();
            }
            apply(menu.quick(key == "f5" ? Command::Save : Command::Load, sandbox.slot()));
        } else if (!key.empty()) {
            sandbox.press(key, ctrl, shift);
        }
    }

    void pointer(double x, double y, double aspect, bool click) {
        if (sandbox.menuOpen()) {
            sandbox.pointer(x, y, aspect, click);
        } else {
            apply(menu.pointer(x, y, aspect, click));
        }
    }

    void tick(double seconds, play::Motion motion = {}) {
        if (!menu.open() || menu.title()) {
            sandbox.tick(seconds, menuOpen() ? play::Motion{} : motion);
            if (!menu.open() && autosave.due(sandbox, seconds)) {
                capture();
            }
        }
    }

    play::Frame result;
    const play::Frame& frame(double aspect) {
        sandbox.updateFrame(result, aspect);
        if (menu.title() && menu.tourAvailable) {
            result.camera = {{65, 122, 109}, 26, -20, 84};
        }
        if (menu.open() && !sandbox.menuOpen()) {
            menu.draw(result, aspect);
        }
        return result;
    }
};

// Exercise the installed file adapter without touching the player's profile.
struct VerificationFolder {
    fs::path path = fs::temp_directory_path() / ("playroom-verify-" + std::to_string(SDL_GetPerformanceCounter()));
    VerificationFolder() {
        if (!fs::create_directory(path)) {
            throw std::runtime_error("Cannot create a temporary profile");
        }
    }
    ~VerificationFolder() {
        std::error_code error;
        fs::remove_all(path, error);
    }
};

void verifyAutosaves(Session& session) {
    const auto manual = session.sandbox.save();
    session.press("rightbracket");
    session.press("f5"); // Move the active layout to slot 2.
    session.sandbox.operate(-1);
    session.tick(5);
    const auto timed = session.sandbox.save();
    if (readLayout(session.autoFile(2, 0)) != timed || timed == manual) {
        throw std::runtime_error("Timed autosave failed");
    }
    session.press("rightbracket"); // Selecting slot 3 should leave recovery in slot 2.
    session.tick(.1);
    session.press("escape");
    const auto& history = session.menu.autosaves;
    if (history.size() != 2 || history[0].slot != 2 || history[0].index != 1 ||
        readLayout(session.autoFile(2, 1)) != session.sandbox.save()) {
        throw std::runtime_error("Pause did not show the current autosave");
    }
    session.press("enter");
    session.press("leftbracket");
    session.tick(.1);
    const auto beforeLoad = session.sandbox.save();
    session.press("f9");
    session.press("right");
    session.press("enter");
    if (readLayout(session.autoFile(2, 2)) != beforeLoad || session.sandbox.save() != manual) {
        throw std::runtime_error("Quick load failed to preserve the outgoing layout");
    }

    // Make the middle file oldest and simulate a clock change before the next write.
    const auto now = fs::file_time_type::clock::now();
    fs::last_write_time(session.autoFile(2, 0), now - std::chrono::minutes(2));
    fs::last_write_time(session.autoFile(2, 1), now - std::chrono::minutes(3));
    fs::last_write_time(session.autoFile(2, 2), now + std::chrono::minutes(1));
    session.press("rightbracket");
    session.tick(.1);
    const auto otherManual = session.sandbox.save();
    session.press("f5"); // Slot 3 now contributes to the same three-file history.
    session.tick(.2);
    const auto latest = session.sandbox.save();
    session.capture();
    session.title();
    session.tick(60);
    session.capture();
    if (history.size() != 3 || history[0].slot != 3 || history[0].file.ticks <= history[1].file.ticks ||
        fs::exists(session.autoFile(2, 1)) || readLayout(session.autoFile(3, 0)) != latest ||
        readLayout(session.autoFile(2, 2)) != beforeLoad || readLayout(session.autoFile(2, 0)) != timed) {
        throw std::runtime_error("Autosave rotation across slots failed");
    }
    session.press("6"); // Title > Autosaves > newest version.
    session.press("1");
    if (session.menuOpen() || session.autosave.slot() != 3 || session.sandbox.save() != latest) {
        throw std::runtime_error("Title autosave restore failed");
    }
    session.press("escape");
    session.press("4"); // Pause > Autosaves > second newest, from slot 2.
    session.press("2");
    session.press("right");
    session.press("enter");
    if (session.menuOpen() || session.autosave.slot() != 2 || session.sandbox.save() != beforeLoad ||
        readLayout(session.file(2)) != manual || readLayout(session.file(3)) != otherManual) {
        throw std::runtime_error("Pause autosave restore changed the wrong layout");
    }

    session.press("escape");
    session.press("4");
    session.press("3");
    fs::remove(session.autoFile(2, 0)); // The requested version vanished before confirmation.
    session.press("right");
    session.press("enter");
    if (!session.menuOpen() || session.menu.error.empty() || session.sandbox.save() != beforeLoad ||
        readLayout(session.file(2)) != manual || readLayout(session.file(3)) != otherManual) {
        throw std::runtime_error("Missing autosave was not handled safely");
    }
}

void verifyPackage() {
    Renderer::verifyFonts();
    VerificationFolder profile;
    Session session(play::makeRoom(), profile.path);
    session.title();
    if (!session.menu.tourAvailable || !session.menu.title() || session.frame(16. / 9.).controls.empty()) {
        throw std::runtime_error("Cannot open the bundled GrandTour.bin or title menu");
    }
    session.press("2"); // Play Grand Tour with no save slots.
    const auto start = session.sandbox.save();
    if (session.menuOpen() || start != session.tour || session.sandbox.network().links().empty()) {
        throw std::runtime_error("Grand Tour failed to round-trip");
    }
    session.press("escape");
    session.tick(.1);
    if (!session.menuOpen() || session.sandbox.save() != start || !fs::is_empty(profile.path)) {
        throw std::runtime_error("Pause failed");
    }
    session.press("enter");
    session.tick(.1);
    if (session.menuOpen() || session.sandbox.save() == start) {
        throw std::runtime_error("Train simulation failed to resume");
    }
    session.title();
    session.press("3");
    if (session.menuOpen() || session.sandbox.save() != session.city ||
        session.sandbox.network().links().size() != 45) {
        throw std::runtime_error("City Express failed to round-trip");
    }
    verifyAutosaves(session);
    std::cout << "Fonts, both examples, title, layout round-trip, pause, resume and autosaves passed.\n";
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

void render(Session& session, Renderer& renderer, SDL_Window* window, const std::string& path = {}) {
    int w, h;
    SDL_GL_GetDrawableSize(window, &w, &h);
    if (w <= 0 || h <= 0) {
        if (!path.empty()) {
            throw std::runtime_error("Cannot capture an empty framebuffer");
        }
        return;
    }
    renderer.draw(session.frame(double(w) / h), w, h);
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
void script(Session& session, Renderer& renderer, SDL_Window* window, const char* path) {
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
            session.press(arg, mod == "ctrl", mod == "shift");
        } else if (cmd == "look" && fields >> a >> b) {
            session.sandbox.look(a, b);
        } else if ((cmd == "wait" || cmd == "move") && fields >> a && a >= 0 && a <= 3600) {
            play::Motion m;
            if (cmd == "move" && !(fields >> m.forward >> m.right >> m.up)) {
                throw std::runtime_error("Expected move SECONDS FORWARD RIGHT UP");
            }
            for (; a > 0; a -= 1. / 60) {
                session.tick(std::min(a, 1. / 60), m);
            }
        } else if (cmd == "capture" && fields >> arg) {
            render(session, renderer, window, arg);
        } else if (cmd == "expect" && std::getline(fields >> std::ws, arg)) {
            const auto frame = session.frame(16. / 9.);
            if (std::none_of(frame.hud.begin(), frame.hud.end(),
                             [&](const play::Ink& ink) { return ink.text.find(arg) != std::string::npos; })) {
                throw std::runtime_error("HUD did not show: " + arg);
            }
        } else {
            throw std::runtime_error("Invalid script command: " + line);
        }
    }
}

void live(Session& session, Renderer& renderer, SDL_Window* window) {
    auto last = SDL_GetPerformanceCounter();
    bool focused = true;
    auto syncCapture = [&] {
        const SDL_bool relative = focused && !session.menuOpen() ? SDL_TRUE : SDL_FALSE;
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
            session.pointer(double(x) / w, double(y) / h, double(pixelsX) / pixelsY, click);
        }
    };
    syncCapture();
    while (!session.quit) {
        SDL_Event event;
        // A shortcut and the subsequent Ctrl release can arrive in the same poll.
        Uint16 eventMods = SDL_GetModState();
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
                eventMods = event.key.keysym.mod;
            }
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
                if (event.key.repeat && !session.sandbox.typing()) {
                    break;
                }
                if (event.key.keysym.sym == SDLK_F10) {
                    return;
                }
                if (event.key.keysym.sym == SDLK_F11) {
                    const bool fullscreen = SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN;
                    SDL_SetWindowFullscreen(window, fullscreen ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                } else {
                    session.press(keyName(event.key.keysym.sym), eventMods & KMOD_CTRL, eventMods & KMOD_SHIFT);
                }
                break;
            case SDL_MOUSEMOTION:
                if (focused && (event.motion.xrel || event.motion.yrel)) {
                    if (session.menuOpen()) {
                        pointer(event.motion.x, event.motion.y, false);
                    } else {
                        const double sensitivity = eventMods & KMOD_SHIFT ? .045 : .115;
                        session.sandbox.look(event.motion.xrel * sensitivity, -event.motion.yrel * sensitivity);
                    }
                }
                break;
            case SDL_MOUSEBUTTONDOWN:
                if (!focused) {
                    break;
                }
                if (session.menuOpen() && event.button.button == SDL_BUTTON_LEFT) {
                    pointer(event.button.x, event.button.y, true);
                } else if (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT) {
                    session.press(event.button.button == SDL_BUTTON_LEFT ? "lmb" : "rmb", eventMods & KMOD_CTRL,
                                  eventMods & KMOD_SHIFT);
                }
                break;
            case SDL_MOUSEWHEEL: {
                int dy = event.wheel.y * (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1);
                for (int n = 0; n < std::abs(dy); ++n) {
                    session.press(dy > 0 ? "wheelup" : "wheeldown", eventMods & KMOD_CTRL, eventMods & KMOD_SHIFT);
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
        const bool ctrl = mods & KMOD_CTRL;
        play::Motion m;
        m.forward = keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S];
        m.right = (!ctrl && keys[SDL_SCANCODE_D]) - keys[SDL_SCANCODE_A];
        m.up = keys[SDL_SCANCODE_SPACE] - (!ctrl && keys[SDL_SCANCODE_C]);
        m.fast = mods & KMOD_ALT;
        m.precise = mods & KMOD_SHIFT;
        session.tick(std::min(dt, .1), m);
        render(session, renderer, window);
    }
}
} // namespace

int main(int argc, char** argv) {
    const bool smoke = argc == 3 && std::string(argv[1]) == "--smoke";
    const bool runScript = argc == 3 && std::string(argv[1]) == "--script";
    const bool verify = argc == 2 && std::string(argv[1]) == "--verify";
    if (argc != 1 && !runScript && !smoke && !verify) {
        std::cerr << "Usage: playtest [--verify | --smoke output.ppm | --script commands.txt]\n";
        return 2;
    }
    try {
        SDL_SetMainReady();
        if (SDL_Init(verify ? 0 : SDL_INIT_VIDEO)) {
            throw std::runtime_error(SDL_GetError());
        }
        if (TTF_Init()) {
            throw std::runtime_error(TTF_GetError());
        }
        if (verify) {
            verifyPackage();
            TTF_Quit();
            SDL_Quit();
            return 0;
        }
#ifdef __APPLE__
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#else
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif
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
            return SDL_CreateWindow("Playroom Preview", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width,
                                    height, flags);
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
            Session session(std::move(room), saveFolder(runScript || smoke), runScript || smoke);
            if (smoke) {
                render(session, renderer, window, argv[2]);
            } else if (runScript) {
                script(session, renderer, window, argv[2]);
            } else {
                session.title();
                live(session, renderer, window);
                session.capture();
            }
        }
        SDL_GL_DeleteContext(context);
        SDL_DestroyWindow(window);
        TTF_Quit();
        SDL_Quit();
    } catch (const std::exception& e) {
        if (argc == 1) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Playroom Preview", e.what(), nullptr);
        }
        std::cerr << "playtest: " << e.what() << "\n";
        return 1;
    }
}
