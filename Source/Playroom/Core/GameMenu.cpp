#include "GameMenu.h"
#include "HudPaint.h"
#include "Sandbox.h"

namespace play {
using Cmd = MenuCommand;

int GameMenu::latest() const {
    int best = 0;
    for (int i = 0; i < int(slots.size()); ++i) {
        if (slots[i].occupied && (!best || slots[i].ticks > slots[best - 1].ticks)) {
            best = i + 1;
        }
    }
    return best;
}

int GameMenu::firstEmpty() const {
    for (int i = 0; i < int(slots.size()); ++i) {
        if (!slots[i].occupied) {
            return i + 1;
        }
    }
    return 1;
}

bool GameMenu::start(Sandbox& session, Cmd command, const std::vector<uint8_t>& initial,
                     const std::vector<uint8_t>& tour, const std::vector<uint8_t>& city) {
    const auto& layout = command == Cmd::CityExpress ? city : command == Cmd::Tour ? tour : initial;
    if (!session.load(layout)) {
        error = "Could not open this layout.";
        return false;
    }
    session.setSlot(firstEmpty());
    if (command == Cmd::CityExpress) {
        session.enterBuildView({{202, 225, 98}, 30, -26});
        session.notice("City Express   ·   B to walk   ·   Aim at a train and press V to ride");
    } else {
        session.notice(command == Cmd::Tour ? "Grand Tour   ·   Aim at a train and press V to ride"
                                            : "Welcome home   ·   Tab for toys   ·   H for controls");
    }
    return true;
}

std::vector<GameMenu::Entry> GameMenu::entries() const {
    if (!atTitle) {
        return {{Cmd::Resume, "Resume"},         {Cmd::Save, "Save layout"},  {Cmd::Load, "Load layout"},
                {Cmd::RestoreAuto, "Autosaves"}, {Cmd::Controls, "Controls"}, {Cmd::Title, "Title screen"},
                {Cmd::Quit, "Quit game"}};
    }
    std::vector<Entry> items;
    if (int recent = latest()) {
        items.push_back({Cmd::Load, "Continue     ·     Slot " + std::to_string(recent)});
    }
    items.push_back({Cmd::NewRoom, "New playroom"});
    if (tourAvailable) {
        items.push_back({Cmd::Tour, "Play Grand Tour"});
    }
    if (cityAvailable) {
        items.push_back({Cmd::CityExpress, "Play City Express"});
    }
    items.push_back({Cmd::Load, "Load layout"});
    items.push_back({Cmd::RestoreAuto, "Autosaves"});
    items.push_back({Cmd::Controls, "Controls"});
    items.push_back({Cmd::Quit, "Quit game"});
    return items;
}

void GameMenu::show(bool titleScreen, int activeSlot) {
    atTitle = titleScreen;
    page = Page::Main;
    active = std::clamp(activeSlot, 1, 9);
    target = active;
    cursor = 0;
    error.clear();
}

void GameMenu::close() {
    page = Page::Closed;
    atTitle = false;
    error.clear();
}

void GameMenu::back() {
    error.clear();
    if (page == Page::Confirm) {
        page = previous;
        cursor = previousCursor;
    } else if (page == Page::Main) {
        if (!atTitle) {
            close();
        }
    } else {
        page = Page::Main;
        cursor = 0;
    }
}

MenuCommand GameMenu::request(Cmd command) {
    if (command == Cmd::Load && !slots[target - 1].occupied) {
        error = "This slot is empty.";
        return Cmd::None;
    }
    const bool destructive = command == Cmd::Save
                                 ? slots[target - 1].occupied
                                 : !atTitle && (command == Cmd::Load || command == Cmd::RestoreAuto ||
                                                command == Cmd::Title || command == Cmd::Quit);
    if (!destructive) {
        return command;
    }
    pending = command;
    previous = page;
    previousCursor = cursor;
    page = Page::Confirm;
    cursor = 0; // Never discard or overwrite by repeating Enter.
    return Cmd::None;
}

MenuCommand GameMenu::quick(Cmd command, int number) {
    if (open() || (command != Cmd::Load && command != Cmd::Save)) {
        return Cmd::None;
    }
    active = target = std::clamp(number, 1, 9);
    if (command == Cmd::Load && !slots[target - 1].occupied) {
        return Cmd::Load; // Let the host display the usual missing-slot message.
    }
    return request(command);
}

MenuCommand GameMenu::choose() {
    error.clear();
    if (page == Page::Confirm) {
        const bool accept = cursor == 1;
        back();
        return accept ? pending : Cmd::None;
    }
    if (page == Page::Save || page == Page::Load) {
        target = cursor + 1;
        return request(page == Page::Save ? Cmd::Save : Cmd::Load);
    }
    if (page == Page::Autosaves) {
        const auto& entry = autosaves.at(cursor);
        target = entry.slot;
        selectedAuto = entry.index;
        return request(Cmd::RestoreAuto);
    }
    if (page != Page::Main) {
        return Cmd::None;
    }
    const auto command = entries().at(cursor).command;
    if (command == Cmd::Load && atTitle && cursor == 0) {
        target = latest();
        return request(Cmd::Load);
    }
    if (command == Cmd::Save || command == Cmd::Load) {
        page = command == Cmd::Save ? Page::Save : Page::Load;
        cursor = ((atTitle && latest()) ? latest() : active) - 1;
        return Cmd::None;
    }
    if (command == Cmd::RestoreAuto) {
        page = Page::Autosaves;
        cursor = 0;
        return Cmd::None;
    }
    return request(command);
}

MenuCommand GameMenu::press(const std::string& key) {
    if (!open()) {
        return Cmd::None;
    }
    if (atTitle && page == Page::Main && key == "n") {
        return Cmd::NewRoom;
    }
    const bool grid = page == Page::Save || page == Page::Load;
    const int count = grid                      ? 9
                      : page == Page::Confirm   ? 2
                      : page == Page::Autosaves ? int(autosaves.size())
                                                : int(entries().size());
    if (key == "escape" || key == "rmb") {
        back();
    } else if (count == 0) {
        return Cmd::None;
    } else if (key == "enter" || key == "space") {
        return choose();
    } else if (key.size() == 1 && key[0] >= '1' && key[0] < '1' + count && page != Page::Confirm) {
        cursor = key[0] - '1';
        return choose();
    } else if (key == "home" || key == "end") {
        cursor = key == "home" ? 0 : count - 1;
    } else if (key == "up" || key == "down" || key == "left" || key == "right" || key == "wheelup" ||
               key == "wheeldown" || key == "tab") {
        const int step = grid && (key == "up" || key == "down") ? 3 : 1;
        cursor = (cursor + count + ((key == "up" || key == "left" || key == "wheelup") ? -step : step)) % count;
        error.clear();
    }
    return Cmd::None;
}

MenuCommand GameMenu::pointer(double x, double y, double aspect, bool click) {
    if (!open() || !(aspect > 0)) {
        return Cmd::None;
    }
    Frame menu;
    draw(menu, aspect);
    const double scale = hudScale(aspect, 1.);
    x *= aspect / scale;
    y /= scale;
    for (const auto& region : menu.controls) {
        if (x >= region.x && x < region.x + region.w && y >= region.y && y < region.y + region.h) {
            if (region.action == UiAction::Close) {
                if (click) {
                    back();
                }
            } else {
                cursor = region.index;
                if (click) {
                    return choose();
                }
            }
            break;
        }
    }
    return Cmd::None;
}

void GameMenu::draw(Frame& frame, double aspect) const {
    using namespace hudStyle;
    frame.hud.clear();
    frame.controls.clear();
    if (!open()) {
        return;
    }
    const double scale = hudScale(aspect, 1.), width = aspect / scale, height = 1. / scale;
    Paint p{frame};
    const bool main = page == Page::Main, confirm = page == Page::Confirm, history = page == Page::Autosaves;
    const auto list = entries();
    const double w = main ? 430 : confirm ? 572 : history ? 710 : 890;
    const double h = main ? 211 + list.size() * 63 : confirm ? 255 : history ? 208 + autosaves.size() * 76 : 552;
    const double x = main && atTitle ? width * .058 : (width - w) / 2;
    const double y = (height - h) / 2;
    auto region = [&](double a, double b, double dx, double dy, int i) {
        frame.controls.push_back({a, b, dx, dy, i < 0 ? UiAction::Close : UiAction::Choose, i});
    };
    p.box(0, 0, width, height, deep, 0, atTitle && main ? .10 : .46);
    p.shadow(x, y, w, h, 24);
    p.box(x, y, w, h, deep, 24, .985);
    p.mark(x + 30, y + 32);
    const std::string badge = atTitle ? "TOY RAILWAY" : "LAYOUT   /   " + std::to_string(active);
    p.label(x + 79, y + 33, w - 145, 23, badge, mint, true);
    if (!main) {
        p.box(x + w - 118, y + 23, 91, 40, 0x315552, 12);
        p.center(x + w - 118, y + 31, 91, 22, "Back", cream);
        region(x + w - 118, y + 23, 91, 40, -1);
    }
    if (main) {
        p.label(x + 28, y + 66, w - 56, 73, atTitle ? "Playroom" : "Paused", cream, true);
        for (int i = 0; i < int(list.size()); ++i) {
            const double top = y + 158 + 63 * i;
            const bool on = cursor == i;
            p.box(x + 25, top, w - 50, 54, on ? gold : 0x214a47, 13);
            p.center(x + 40, top + 15, 25, 22, std::to_string(i + 1), on ? spruce : mint);
            p.label(x + 85, top + 12, w - 158, 29, list[i].label, on ? deep : cream, true);
            if (on) {
                p.center(x + w - 76, top + 6, 45, 39, "›", spruce);
            }
            region(x + 25, top, w - 50, 54, i);
        }
        p.center(x + 12, y + h - 42, w - 24, 20,
                 error.empty() ? (atTitle ? "Arrows to choose    ·    Enter to play" : "Esc to resume") : error,
                 error.empty() ? mint : gold, false);
        return;
    }
    if (confirm) {
        const std::string number = std::to_string(target);
        const std::string verb = pending == Cmd::Save          ? "Overwrite"
                                 : pending == Cmd::Load        ? "Load"
                                 : pending == Cmd::RestoreAuto ? "Restore"
                                 : pending == Cmd::Title       ? "Leave"
                                                               : "Quit";
        const auto question = pending == Cmd::Save          ? "Overwrite slot " + number + "?"
                              : pending == Cmd::Load        ? "Load slot " + number + "?"
                              : pending == Cmd::RestoreAuto ? "Restore autosave for slot " + number + "?"
                              : pending == Cmd::Title       ? "Return to the title screen?"
                                                            : "Quit Playroom?";
        p.label(x + 29, y + 83, w - 58, 38, question, cream, true);
        p.label(x + 30, y + 127, w - 60, 23,
                pending == Cmd::Save ? "The previous save in this slot will be replaced."
                                     : "Any unsaved changes will be lost.",
                cream);
        const double button = (w - 72) / 2;
        for (int i = 0; i < 2; ++i) {
            const auto left = x + 29 + i * (button + 14);
            p.box(left, y + 174, button, 53, cursor == i ? gold : jade, 12);
            p.center(left, y + 186, button, 27, i ? verb : "Cancel", cursor == i ? deep : white);
            region(left, y + 174, button, 53, i);
        }
        return;
    }
    if (history) {
        p.label(x + 28, y + 66, w - 56, 51, "Autosaves", cream, true);
        if (autosaves.empty()) {
            p.label(x + 30, y + 139, w - 60, 28, "No autosaves yet.", mint);
            return;
        }
        for (int i = 0; i < int(autosaves.size()); ++i) {
            const auto& entry = autosaves[i];
            const double top = y + 141 + i * 76;
            const bool on = cursor == i;
            p.box(x + 28, top, w - 56, 65, on ? gold : 0x214a47, 14);
            p.center(x + 43, top + 20, 26, 24, std::to_string(i + 1), on ? spruce : mint);
            p.label(x + 90, top + 17, 94, 30, "Slot " + std::to_string(entry.slot), on ? deep : cream, true);
            p.label(x + 202, top + 19, w - 364, 26, entry.file.stamp, on ? deep : cream);
            if (i == 0) {
                p.label(x + w - 143, top + 20, 94, 24, "Latest", on ? spruce : mint, true, Align::Right);
            }
            region(x + 28, top, w - 56, 65, i);
        }
        p.label(x + 30, y + h - 47, w - 60, 22,
                error.empty() ? "Choose a version to restore. Manual saves stay unchanged." : error,
                error.empty() ? mint : gold);
        return;
    }
    p.label(x + 28, y + 66, w - 56, 51, page == Page::Save ? "Save layout" : "Load layout", cream, true);
    for (int i = 0; i < 9; ++i) {
        const auto& entry = slots[i];
        const double left = x + 28 + (i % 3) * 282, top = y + 146 + (i / 3) * 116;
        const bool on = cursor == i;
        const unsigned tint = on ? deep : entry.occupied ? cream : mint;
        p.box(left, top, 270, 104, on ? gold : 0x214a47, 14);
        p.label(left + 19, top + 17, 220, 31, "Slot " + std::to_string(i + 1), tint, true);
        if (!atTitle && active == i + 1) {
            p.label(left + 130, top + 20, 118, 22, "Current", tint, true, Align::Right);
        }
        p.label(left + 19, top + 59, 230, 24, entry.occupied ? entry.stamp : "Empty", tint);
        region(left, top, 270, 104, i);
    }
    p.label(x + 30, y + h - 47, w - 60, 22,
            error.empty() ? "Click a slot or press 1–9     ·     Esc to go back" : error,
            error.empty() ? mint : gold);
}
} // namespace play
