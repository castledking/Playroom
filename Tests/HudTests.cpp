#include "GameMenu.h"
#include "ItemIcon.h"
#include "Sandbox.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <set>

namespace {
using namespace play;
constexpr double wide = 16. / 9;

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "HudTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define REQUIRE(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)

Id find(const Sandbox& s, const std::string& key) {
    for (const auto& [id, item] : s.layout().objects) {
        if (item.key == key && !item.stored) {
            return id;
        }
    }
    return 0;
}

HitRegion region(const Frame& frame, UiAction action, int index = -1) {
    const auto it = std::find_if(frame.controls.begin(), frame.controls.end(), [&](const HitRegion& target) {
        return target.action == action && (index < 0 || target.index == index);
    });
    REQUIRE(it != frame.controls.end());
    return *it;
}

// A click should retrieve the exact miniature shown at that position, regardless
// of the catalogue sort order, display name or the selected page.
const Item& iconAt(const Frame& frame, int index) {
    const auto card = region(frame, UiAction::Choose, index);
    const Item* result = nullptr;
    for (const auto& ink : frame.hud) {
        const double x = ink.x + ink.w / 2, y = ink.y + ink.h / 2;
        if (ink.icon && x >= card.x && x < card.x + card.w && y >= card.y && y < card.y + card.h) {
            REQUIRE(!result && ink.w > 0 && ink.h > 0 && ink.opacity > 0);
            result = ink.icon;
        }
    }
    REQUIRE(result && !result->key.empty() && !result->shapes.empty());
    return *result;
}

void point(Sandbox& s, HitRegion target, double aspect = wide, bool click = true) {
    const double scale = hudScale(aspect, 1.);
    s.pointer((target.x + target.w / 2) * scale / aspect, (target.y + target.h / 2) * scale, aspect, click);
}

void physicalTotes(double aspect) {
    Sandbox s;
    const auto original = s.save();
    for (const std::string category : {"track", "trains", "structures"}) {
        REQUIRE(s.operate(find(s, "bin." + category)) && s.typing());
        std::set<std::string> seen;
        for (int page = 0;; ++page) {
            const auto frame = s.frame(aspect);
            for (const auto& ink : frame.hud) {
                REQUIRE(ink.text != "1 available" && ink.text != "In room");
            }
            int count = 0;
            for (const auto& control : frame.controls) {
                const double scale = hudScale(aspect, 1.);
                REQUIRE(control.x >= 0 && control.y >= 0 && control.w > 0 && control.h > 0);
                REQUIRE((control.x + control.w) * scale <= aspect + 1e-6);
                REQUIRE((control.y + control.h) * scale <= 1. + 1e-6);
                if (control.action == UiAction::Choose) {
                    REQUIRE(control.index / 9 == page);
                    const Item& item = iconAt(frame, control.index);
                    REQUIRE(item.category == category && seen.insert(item.key).second);
                    ++count;
                }
            }
            REQUIRE(count > 0 && count <= 9);
            if (std::any_of(frame.controls.begin(), frame.controls.end(),
                            [](const auto& control) { return control.action == UiAction::Next; })) {
                point(s, region(frame, UiAction::Next), aspect);
                continue;
            }
            const int index = page * 9 + count - 1;
            const auto target = region(frame, UiAction::Choose, index);
            point(s, target, aspect, false);
            REQUIRE(s.typing() && s.preview().object.key.empty());
            point(s, target, aspect);
            REQUIRE(!s.menuOpen() && s.preview().object.key == iconAt(frame, index).key);
            s.press("escape");
            break;
        }
        if (category == "track") {
            REQUIRE(seen.contains("curve") && seen.contains("left") && seen.contains("right"));
            REQUIRE(seen.contains("ramp.floor") && seen.contains("gray.ramp.floor"));
        } else if (category == "trains") {
            REQUIRE(seen.contains("engine") && seen.contains("car"));
            REQUIRE(seen.contains("silver.engine") && seen.contains("silver.coach"));
        } else {
            REQUIRE(seen.contains("metric.tower") && seen.contains("metric.bridge.blue") &&
                    seen.contains("metric.strut"));
            REQUIRE(seen.contains("alpine.end") && seen.contains("alpine.hill") && seen.contains("alpine.ridge"));
            REQUIRE(seen.contains("incline.mountain") && !seen.contains("alpine.curl"));
            REQUIRE(seen.contains("mountain.peak") && seen.contains("mountain.buffer"));
            REQUIRE(!seen.contains("alpine.summit") && !seen.contains("mountain.base") &&
                    !seen.contains("mountain.stop") && !seen.contains("mountain.loaded"));
            REQUIRE(!seen.contains("alpine.lodge") && !seen.contains("alpine.tray") &&
                    !seen.contains("mountain.tray"));
            REQUIRE(!seen.contains("alpine.approach") && !seen.contains("alpine.extension"));
            REQUIRE(!seen.contains("alpine.ramp") && !seen.contains("mountain.ramp"));
            REQUIRE(seen.contains("metric.plinth") && seen.contains("metric.plinth.gray"));
            REQUIRE(seen.contains("metric.grand.hall") && !seen.contains("metric.grand.station") &&
                    !seen.contains("grand.station"));
        }
    }
    REQUIRE(s.save() == original);
}

void keyboardAndPages() {
    Sandbox s;
    const auto camera = s.camera();
    s.press("tab");
    s.look(50, -30);
    s.tick(.1, {1, 1, 1});
    REQUIRE((s.camera().pos - camera.pos).length() < 1e-6);
    REQUIRE(s.camera().yaw == camera.yaw && s.camera().pitch == camera.pitch);
    const auto first = s.frame(wide);
    s.press("right");
    s.press("down");
    s.press("enter");
    REQUIRE(s.preview().object.key == iconAt(first, 4).key);
    s.press("escape");
    s.press("tab");
    // The last column should wrap to the last item in that column, even
    // when the catalogue ends on an incomplete row.
    s.press("right");
    s.press("right");
    s.press("up");
    s.press("down");
    s.press("enter");
    REQUIRE(s.preview().object.key == iconAt(first, 2).key);
    s.press("escape");
    s.press("tab");
    s.press("pagedown");
    const auto second = s.frame(wide);
    s.press("pageup");
    REQUIRE(iconAt(s.frame(wide), 0).key == iconAt(first, 0).key);
    point(s, region(first, UiAction::Next));
    point(s, region(s.frame(wide), UiAction::Previous));
    REQUIRE(iconAt(s.frame(wide), 0).key == iconAt(first, 0).key);
    s.press("pagedown");
    s.press("2");
    REQUIRE(s.preview().object.key == iconAt(second, 10).key);
}

void filtersAndStorage() {
    Sandbox s;
    s.press("tab");
    s.pointer(.001, .001, wide, true);
    REQUIRE(s.preview().object.key.empty());
    if (!s.menuOpen()) {
        s.press("tab");
    }
    const auto trainTab = region(s.frame(wide), UiAction::Category, 2);
    point(s, trainTab);
    REQUIRE(region(s.frame(wide), UiAction::Category, 2).y == trainTab.y);
    REQUIRE(iconAt(s.frame(wide), 0).category == "trains");
    s.press("z");
    s.press("z");
    const auto empty = s.frame(wide);
    REQUIRE(region(empty, UiAction::Category, 2).y == trainTab.y);
    REQUIRE(std::none_of(empty.controls.begin(), empty.controls.end(),
                         [](const HitRegion& target) { return target.action == UiAction::Choose; }));
    point(s, region(empty, UiAction::Clear));
    REQUIRE(iconAt(s.frame(wide), 1).category == "trains");
    point(s, region(s.frame(wide), UiAction::Category, 1));
    REQUIRE(iconAt(s.frame(wide), 0).category == "track");
    point(s, region(s.frame(wide), UiAction::Close));
    REQUIRE(!s.menuOpen() && s.preview().object.key.empty());

    // A caption can be more specific than the original item name ("Bridge").
    s.press("tab");
    for (char c : std::string("truss")) {
        s.press(std::string(1, c));
    }
    REQUIRE(iconAt(s.frame(wide), 0).key == "metric.bridge");
    const auto match = s.frame(wide);
    const auto card = region(match, UiAction::Choose, 0);
    const auto footer =
        std::find_if(match.hud.begin(), match.hud.end(), [](const Ink& ink) { return ink.text == "1 item"; });
    REQUIRE(footer != match.hud.end() && footer->y > card.y + card.h && footer->y < card.y + 2 * card.h);
    s.press("escape");

    const Id phone = find(s, "phone");
    REQUIRE(phone && s.store(phone));
    s.press("l");
    const auto stored = s.frame(wide);
    REQUIRE(iconAt(stored, 0).key == "phone");
    point(s, region(stored, UiAction::Choose, 0));
    REQUIRE(s.preview().object.id == phone);
}

void elevationFilter() {
    Sandbox s;
    const auto original = s.save();
    s.press("tab");
    const auto first = s.frame(wide);
    const auto check = region(first, UiAction::ToggleMetricSupports);
    REQUIRE(std::any_of(first.hud.begin(), first.hud.end(),
                        [](const Ink& ink) { return ink.text == "Show 10.2cm supported objects"; }));
    REQUIRE(check.y >= region(first, UiAction::Category).y + region(first, UiAction::Category).h);
    REQUIRE(check.y + check.h <= region(first, UiAction::Choose).y);
    s.press("end");
    point(s, check);
    REQUIRE(region(s.frame(wide), UiAction::Choose).index == 0);
    std::set<std::string> keys;
    for (;;) {
        const auto page = s.frame(wide);
        for (const auto& action : page.controls) {
            if (action.action == UiAction::Choose) {
                REQUIRE(keys.insert(iconAt(page, action.index).key).second);
            }
        }
        if (std::none_of(page.controls.begin(), page.controls.end(),
                         [](const auto& action) { return action.action == UiAction::Next; })) {
            break;
        }
        point(s, region(page, UiAction::Next));
    }
    for (const std::string key : {"bridge", "bridge.blue", "bridge.red", "bridge.rainbow", "tower",
                                  "hill.straight", "hill.curve", "grand.hall", "strut", "support", "incline"}) {
        REQUIRE(keys.contains(key) && !keys.contains("metric." + key));
    }
    for (const auto* key : {"metric.left", "metric.right", "alpine.end", "alpine.hill", "alpine.ridge",
                            "grand.station", "metric.grand.station"}) {
        REQUIRE(!keys.contains(key));
    }
    for (const auto* key : {"metric.curve", "metric.jumbo", "alpine.truck", "mountain.peak", "incline.mountain",
                            "metric.plinth", "metric.plinth.gray"}) {
        REQUIRE(keys.contains(key));
    }
    s.press("escape");
    s.press("tab");
    point(s, region(s.frame(wide), UiAction::Category, 3));
    for (char c : std::string("clock tower")) {
        s.press(c == ' ' ? "space" : std::string(1, c));
    }
    REQUIRE(iconAt(s.frame(wide), 0).key == "tower");
    point(s, check);
    REQUIRE(iconAt(s.frame(wide), 0).key == "metric.tower");
    REQUIRE(s.save() == original);
}

void straightCatalogue() {
    Sandbox s;
    for (const std::string prefix : {"", "gray "}) {
        s.press("tab");
        point(s, region(s.frame(wide), UiAction::Category, 1));
        for (char c : prefix + "straight") {
            s.press(c == ' ' ? "space" : std::string(1, c));
        }
        const auto page = s.frame(wide);
        const std::map<double, std::string> expected{{7.62, "Short straight"},     {10, "Half straight"},
                                                     {15.24, "Standard straight"}, {20, "Medium straight"},
                                                     {22.86, "Long straight"},     {40, "Extra-long straight"}};
        std::set<double> lengths;
        for (int i = 0; i < int(expected.size()); ++i) {
            const auto& item = iconAt(page, i);
            const auto& def = rails().at(item.key);
            const double run = std::round(def.paths[0].length * 100) / 100;
            REQUIRE(expected.contains(run) && lengths.insert(run).second);
            REQUIRE(grayTrack(item.key) == !prefix.empty());
            REQUIRE(item.label == (prefix.empty() ? "" : "Gray ") + expected.at(run));
            REQUIRE(hasRaisedVariant(item.key));
        }
        s.press("escape");
    }
}

void renderCatalogue() {
    // A previously stored R38 piece also exposes every old repair part.
    Layout saved;
    saved.objects.emplace(1, Object{1, "legacy.curve", {}, 0, true});
    Sandbox s;
    REQUIRE(s.load(encodeLayout(saved, saved.network())));
    s.press("tab");
    std::set<std::string> rendered;
    for (;;) {
        const auto frame = s.frame(wide);
        const HitRegion* next = nullptr;
        for (const auto& target : frame.controls) {
            if (target.action == UiAction::Next) {
                next = &target;
            } else if (target.action == UiAction::Choose) {
                const Item& item = iconAt(frame, target.index);
                REQUIRE(rendered.insert(item.key).second);
                const auto icon = renderItemIcon(item.key, item.shapes, 96);
                REQUIRE(icon.size == 96 && icon.rgba.size() == 96 * 96 * 4);
                int visible = 0, clear = 0;
                for (size_t i = 3; i < icon.rgba.size(); i += 4) {
                    visible += icon.rgba[i] > 0;
                    clear += icon.rgba[i] == 0;
                }
                REQUIRE(visible > 96 && clear > 96);
            }
        }
        if (!next) {
            break;
        }
        point(s, *next);
    }
    REQUIRE(rendered.contains("legacy.curve") && rendered.contains("metric.tower") && rendered.contains("engine"));
    REQUIRE(rendered.contains("desk") && rendered.contains("bin.track"));
    std::cout << "Verified alpha coverage for " << rendered.size() << " catalogue icons\n";
}

void lookAt(Sandbox& s, Vec3 target) {
    const auto camera = s.camera();
    const auto delta = target - camera.pos;
    s.look(deg(std::atan2(delta.y, delta.x)) - camera.yaw,
           deg(std::atan2(delta.z, std::hypot(delta.x, delta.y))) - camera.pitch);
}

void repeatPlacement() {
    Room room = makeRoom();
    room.spawn = {155, 310, 0};
    Sandbox s(room);
    lookAt(s, {240, 250, 0});
    const size_t start = s.layout().objects.size();
    REQUIRE(s.retrieve("short"));
    s.press("r");
    s.press("pageup");
    s.press("m");
    s.press("lmb", false, true);
    const Id first = find(s, "short");
    REQUIRE(first && s.layout().objects.size() == start + 1);
    REQUIRE(s.preview().object.key == "short" && !s.preview().object.id);
    lookAt(s, {325, 410, 0});
    REQUIRE(s.preview().valid);
    REQUIRE(s.preview().object.pose.yaw == 15 && s.preview().object.pose.pos.z == metric::rise);
    s.press("lmb");
    REQUIRE(s.preview().object.key.empty() && s.layout().objects.size() == start + 2);

    lookAt(s, {225, 325, 0});
    REQUIRE(s.retrieve("short", first) && s.preview().valid);
    s.press("lmb", false, true);
    REQUIRE(s.preview().object.key.empty() && s.layout().objects.size() == start + 2);
    for (const auto& key : {"tower", "metric.tower", "mountain.peak", "alpine.end", "alpine.hill", "alpine.ridge",
                            "incline.mountain"}) {
        Sandbox repeated(room);
        lookAt(repeated, {240, 250, 0});
        REQUIRE(repeated.retrieve(key) && repeated.preview().valid);
        repeated.press("lmb", false, true);
        const Id original = find(repeated, key);
        REQUIRE(original && repeated.preview().object.key == key && !repeated.preview().object.id);
        lookAt(repeated, {325, 410, 0});
        REQUIRE(repeated.place());
        const Id copy = repeated.layout().next - 1;
        REQUIRE(original != copy && repeated.layout().get(original) && repeated.layout().get(copy)->key == key);
    }
}

void wheelSpeed() {
    Room room = makeRoom();
    room.spawn = {150, 300, 0};
    Sandbox s(room);
    lookAt(s, {240, 300, 0});
    REQUIRE(s.retrieve("long") && s.place());
    lookAt(s, {260, 300, 0});
    REQUIRE(s.retrieve("engine") && s.place());
    const Id train = find(s, "engine");
    REQUIRE(train && s.focus().id == train);
    const double speed = s.layout().get(train)->speed;
    s.press("wheelup");
    REQUIRE(s.layout().get(train)->speed == speed + 5);
    s.press("x");
    s.press("wheeldown");
    REQUIRE(s.layout().get(train)->speed == -speed);

    // Browsing a menu and changing a held item's reach must leave the train alone.
    s.press("tab");
    s.press("wheelup");
    REQUIRE(s.layout().get(train)->speed == -speed);
    s.press("escape");
    REQUIRE(s.retrieve("short"));
    s.press("wheeldown");
    s.press("escape");
    REQUIRE(s.layout().get(train)->speed == -speed);
    lookAt(s, {260, 400, 0});
    s.press("wheelup"); // Merely having the train selected is insufficient.
    REQUIRE(s.layout().get(train)->speed == -speed);
    s.press("v");
    s.press("wheelup");
    REQUIRE(s.layout().get(train)->speed == -(speed + 5));
}
void gameMenu(double aspect) {
    using Cmd = MenuCommand;
    GameMenu menu;
    menu.tourAvailable = true;
    menu.show(true, 1);
    REQUIRE(menu.title() && menu.firstEmpty() == 1);
    REQUIRE(menu.press("enter") == Cmd::NewRoom);
    REQUIRE(menu.press("2") == Cmd::Tour);
    REQUIRE(menu.press("3") == Cmd::None);
    REQUIRE(menu.press("2") == Cmd::None && !menu.error.empty());
    menu.press("escape");
    REQUIRE(menu.title() && menu.error.empty());
    menu.slots[0] = {true, "Older", 30};
    menu.slots[6] = {true, "Latest", 90};
    REQUIRE(menu.firstEmpty() == 2);
    REQUIRE(menu.press("enter") == Cmd::Load && menu.slot() == 7);
    menu.show(false, 7);
    REQUIRE(menu.press("2") == Cmd::None);
    Frame f;
    menu.draw(f, aspect);
    const auto cell = region(f, UiAction::Choose, 4);
    double scale = hudScale(aspect, 1.);
    REQUIRE(menu.pointer((cell.x + 5) * scale / aspect, (cell.y + 5) * scale, aspect, true) == Cmd::Save);
    REQUIRE(menu.slot() == 5);
    menu.show(false, 7);
    menu.press("2");
    REQUIRE(menu.press("enter") == Cmd::None); // Overwrite confirmation
    REQUIRE(menu.press("enter") == Cmd::None); // Cancel is the default
    REQUIRE(menu.press("1") == Cmd::None);
    menu.press("right");
    REQUIRE(menu.press("enter") == Cmd::Save && menu.slot() == 1);
    menu.show(false, 1);
    menu.press("3");
    REQUIRE(menu.press("7") == Cmd::None);
    menu.press("right");
    REQUIRE(menu.press("enter") == Cmd::Load && menu.slot() == 7);
    menu.show(false, 7);
    REQUIRE(menu.press("5") == Cmd::Controls);
    menu.press("6");
    REQUIRE(menu.press("escape") == Cmd::None && menu.open());
    menu.press("7");
    menu.press("right");
    REQUIRE(menu.press("enter") == Cmd::Quit);
    menu.close();
    REQUIRE(menu.quick(Cmd::Save, 2) == Cmd::Save);
    REQUIRE(menu.quick(Cmd::Save, 7) == Cmd::None && menu.open());
    menu.press("escape");
    REQUIRE(!menu.open());
    REQUIRE(menu.quick(Cmd::Load, 7) == Cmd::None && menu.open());
    menu.press("right");
    REQUIRE(menu.press("enter") == Cmd::Load && menu.slot() == 7);
}

void autosaveMenu(double aspect) {
    using Cmd = MenuCommand;
    GameMenu menu;
    Frame f;
    auto click = [&](UiAction action, int index = -1) {
        menu.draw(f, aspect);
        const auto cell = region(f, action, index);
        const double scale = hudScale(aspect, 1.);
        return menu.pointer((cell.x + cell.w / 2) * scale / aspect, (cell.y + cell.h / 2) * scale, aspect, true);
    };
    menu.tourAvailable = menu.cityAvailable = true;
    menu.show(true, 1);
    REQUIRE(menu.press("5") == Cmd::None);
    for (const auto* key : {"up", "end", "wheeldown", "1", "enter", "space"}) {
        REQUIRE(menu.press(key) == Cmd::None);
    }
    menu.draw(f, aspect);
    REQUIRE(f.controls.size() == 1 && f.controls.front().action == UiAction::Close);
    REQUIRE(
        std::any_of(f.hud.begin(), f.hud.end(), [](const Ink& ink) { return ink.text == "No autosaves yet."; }));
    REQUIRE(click(UiAction::Close) == Cmd::None);

    // The physical file indices differ from the row numbers after rotation.
    menu.autosaves = {{8, 2, {true, "2026-04-05  10:02:00 UTC", 90}},
                      {3, 0, {true, "2026-04-05  10:01:00 UTC", 50}},
                      {8, 1, {true, "2026-04-05  10:00:00 UTC", 20}}};
    REQUIRE(menu.firstEmpty() == 1 && menu.press("enter") == Cmd::NewRoom);
    REQUIRE(menu.press("3") == Cmd::CityExpress);
    REQUIRE(menu.press("4") == Cmd::None); // Load only offers manual saves.
    REQUIRE(menu.press("3") == Cmd::None && !menu.error.empty());
    menu.press("escape");
    REQUIRE(menu.press("5") == Cmd::None);
    menu.draw(f, aspect);
    REQUIRE(f.controls.size() == 4); // Three versions and Back.
    for (int i = 0; i < 3; ++i) {
        const auto row = region(f, UiAction::Choose, i);
        auto contains = [&](const std::string& text) {
            return std::any_of(f.hud.begin(), f.hud.end(), [&](const Ink& ink) {
                return ink.text == text && ink.y >= row.y && ink.y + ink.h <= row.y + row.h;
            });
        };
        REQUIRE(contains("Slot " + std::to_string(menu.autosaves[i].slot)));
        REQUIRE(contains(menu.autosaves[i].file.stamp));
        REQUIRE(contains("Latest") == (i == 0));
    }
    REQUIRE(menu.press("enter") == Cmd::RestoreAuto && menu.slot() == 8 && menu.autoIndex() == 2);
    REQUIRE(menu.press("4") == Cmd::None);
    REQUIRE(menu.press("2") == Cmd::RestoreAuto && menu.slot() == 3 && menu.autoIndex() == 0);
    menu.press("rmb");
    REQUIRE(menu.press("enter") == Cmd::NewRoom);

    menu.slots[6] = {true, "Manual", 10};
    menu.show(true, 1);
    REQUIRE(menu.press("enter") == Cmd::Load && menu.slot() == 7);
    REQUIRE(click(UiAction::Choose, 5) == Cmd::None);
    REQUIRE(click(UiAction::Choose, 2) == Cmd::RestoreAuto && menu.slot() == 8 && menu.autoIndex() == 1);
    REQUIRE(click(UiAction::Close) == Cmd::None);
    REQUIRE(menu.press("enter") == Cmd::Load && menu.slot() == 7);

    menu.show(false, 3);
    REQUIRE(menu.press("4") == Cmd::None);
    REQUIRE(menu.press("enter") == Cmd::None && menu.slot() == 8); // Latest, even when paused in another slot.
    menu.press("escape");
    menu.press("down");
    REQUIRE(menu.press("enter") == Cmd::None); // Ask before replacing the current room.
    REQUIRE(menu.press("enter") == Cmd::None); // Cancel returns to the same version.
    REQUIRE(menu.press("enter") == Cmd::None);
    menu.press("right");
    REQUIRE(menu.press("enter") == Cmd::RestoreAuto && menu.slot() == 3 && menu.autoIndex() == 0);
    menu.press("escape");
    REQUIRE(menu.press("enter") == Cmd::Resume);

    menu.autosaves.resize(1);
    menu.show(true, 1);
    menu.press("6");
    REQUIRE(menu.press("2") == Cmd::None);
    menu.press("wheelup");
    REQUIRE(menu.press("enter") == Cmd::RestoreAuto && menu.slot() == 8 && menu.autoIndex() == 2);
    menu.close();
    REQUIRE(menu.quick(Cmd::RestoreAuto, 3) == Cmd::None && !menu.open());
    REQUIRE(menu.quick(Cmd::Save, 3) == Cmd::Save && menu.slot() == 3);
}
} // namespace

int main() {
    {
        Sandbox web;
        web.setSessionOnly(true);
        const auto entrance = web.camera();
        web.enterBuildView({{513, 335, 125}, 101, -24, 86});
        web.press("b");
        REQUIRE(web.camera().yaw == entrance.yaw && web.camera().pitch == entrance.pitch);
        auto visible = [&](std::string_view label) {
            const auto frame = web.frame(wide);
            return std::any_of(frame.hud.begin(), frame.hud.end(),
                               [&](const Ink& ink) { return ink.text.find(label) != std::string::npos; });
        };
        web.press("rightbracket");
        REQUIRE(web.slot() == 1 && visible("Web") && !visible("Slot "));
        web.press("h");
        REQUIRE(visible("Pause or cancel") && !visible("F5") && !visible("F9"));
        web.press("escape");
        web.press("tab");
        web.press("rightbracket");
        REQUIRE(web.typing() && web.slot() == 1);
    }
    for (double aspect : {9. / 16, 4. / 3, wide, 21. / 9}) {
        physicalTotes(aspect);
        gameMenu(aspect);
        autosaveMenu(aspect);
    }
    keyboardAndPages();
    filtersAndStorage();
    elevationFilter();
    straightCatalogue();
    renderCatalogue();
    repeatPlacement();
    wheelSpeed();
    std::cout << "HUD tests passed\n";
}
