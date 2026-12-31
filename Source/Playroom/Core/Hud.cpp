#include "Sandbox.h"

#include "HudPaint.h"

namespace play {
using namespace hudStyle;

// Keep compact captions and the original catalogue labels searchable.
Sandbox::Caption Sandbox::describe(const Item& item) {
    const auto cm = [](double n) { return std::to_string(int(n)) + " cm"; };
    const auto angle = [](double n) { return std::to_string(int(n)) + "°"; };
    static const std::map<std::string, Caption> captions{
        {"metric.curve", {"Standard curve", "90° · R15.24"}},
        {"metric.jumbo", {"Jumbo curve", "90° · R22.86"}},
        {"metric.incline", {"Straight incline", "38.1 cm · 10.2 cm rise"}},
        {"metric.left", {"Left incline", "90° · 10.2 cm rise"}},
        {"metric.right", {"Right incline", "90° · 10.2 cm rise"}},
        {"metric.plinth", {"Mountain platform", "5.4 cm · Elevated support"}},
        {"metric.plinth.gray", {"Gray mountain platform", "5.4 cm · Gray strut"}},
        {"mountain.peak", {"Mountain base", "Center joint · 36 cm"}},
        {"mountain.loaded", {"Mountain base", "Crate in tray"}},
        {"mountain.buffer", {"Mountain end stop", "Green · 16 cm"}},
        {"mountain.base", {"Mountain base", "Edge joint · 36 cm"}},
        {"mountain.tray", {"Mountain base", "Crate in tray"}},
        {"mountain.stop", {"Mountain end stop", "Green · 32 cm"}},
        {"mountain.ramp", {"Legacy direct ramp", "Classic · 36 cm rise"}},
        {"alpine.ridge", {"Mountain ramp", "Hill arch to summit"}},
        {"alpine.summit", {"Legacy mountain ramp", "Edge joint · 45.72 cm"}},
        {"alpine.approach", {"Legacy lower ramp", "Hill arch to lodge"}},
        {"alpine.extension", {"Legacy upper ramp", "20.4 to 36 cm"}},
        {"alpine.ramp", {"Legacy direct ramp", "Lodge · 20.4 cm rise"}},
        {"ramp.floor", {"Floor ramp", "Truck · Ground only"}},
        {"alpine.end", {"Mountain curl", "Ground · End stop"}},
        {"alpine.curl", {"Mountain curl", "Ground · Open end"}},
        {"alpine.hill", {"Mountain hill", "Tunnel · 1 level"}},
        {"alpine.lodge", {"Mountain lodge", "Chute · 2 levels"}},
        {"alpine.tray", {"Mountain lodge", "Crate in tray"}},
        {"alpine.truck", {"Cargo truck", "Mountain · Loaded"}},
        {"alpine.empty", {"Cargo truck", "Mountain · Empty"}},
        {"alpine.crate", {"Cargo crate", "Mountain freight"}},
        {"curve", {"Curve", angle(curveDegrees) + " bend"}},
        {"curve.tight.90", {"Tight curve", "90° · R20"}},
        {"curve.90", {"Quarter curve", "90° · R40"}},
        {"curve.long.45", {"Long curve 45°", "Outer · R60"}},
        {"curve.long.90", {"Long curve 90°", "Outer · R60"}},
        {"fork.left", {"Small left fork", "90° · R20"}},
        {"fork.right", {"Small right fork", "90° · R20"}},
        {"fork.y", {"Y switch", "Left or right · 45°"}},
        {"fork.three", {"3-way fork", "Left · Straight · Right"}},
        {"fork.t", {"T junction", "3 switches · 90°"}},
        {"parallel.left", {"Parallel fork L", "20 cm left"}},
        {"parallel.right", {"Parallel fork R", "20 cm right"}},
        {"bridge.rainbow", {"Rainbow bridge", "Train lights · 40 cm"}},
        {"left", {"Left switch", angle(curveDegrees) + " branch"}},
        {"right", {"Right switch", angle(curveDegrees) + " branch"}},
        {"crossing", {"Crossing", cm(longRun)}},
        {"crossing.compact", {"Compact crossing", cm(shortRun)}},
        {"stop", {"End stop", "Buffer track"}},
        {"bridge", {"Truss bridge", cm(longRun) + " span"}},
        {"bridge.red", {"Red bridge", "Suspension"}},
        {"bridge.blue", {"Blue bridge", "Suspension"}},
        {"tower", {"Clock tower", "3 levels · 6 exits"}},
        {"hill.curve", {"Tunnel hill", "Curved top"}},
        {"hill.straight", {"Tunnel hill", "Straight top"}},
        {"incline", {"Straight incline", cm(railRise) + " rise"}},
        {"incline.left", {"Left incline", angle(2 * curveDegrees) + " climb"}},
        {"incline.right", {"Right incline", angle(2 * curveDegrees) + " climb"}},
        {"incline.mountain", {"Mountain incline", cm(mountainRise) + " rise"}},
        {"mountain", {"Mountain", "Summit stop"}},
        {"station", {"Station", cm(longRun) + " platform"}},
        {"grand.station", {"Grand Central Station", "2 fitted · 3 bays"}},
        {"grand.hall", {"Grand Central Hall", "3 open bays · 1 upper"}},
        {"city", {"City Center", "Yellow tower · 4-way"}},
        {"express", {"Express locomotive", "Motorized"}},
        {"coach", {"Express coach", "Passenger carriage"}},
        {"silver.engine", {"Silver streamliner", "Motorized locomotive"}},
        {"silver.coach", {"Silver coach", "Passenger carriage"}},
        {"strut", {"Strut", cm(railRise) + " · stackable"}},
        {"support", {"Elevated support", cm(railRise) + " · stackable"}},
        {"engine", {"Locomotive", "Motorized"}},
        {"car", {"Passenger carriage", "Couples to train"}}};
    const auto family = railFamily(item.key);
    const auto profile = railProfile(item.key);
    if (const auto* size = straightSize(profile)) {
        auto length = std::to_string(size->run);
        length.erase(length.find_last_not_of('0') + 1);
        if (length.back() == '.') {
            length.pop_back();
        }
        return {item.label, length + " cm"};
    }
    const bool scaled = profile.starts_with("metric.") && !captions.count(profile);
    const auto found = captions.find(scaled ? mouldKey(profile) : profile);
    Caption result = found == captions.end() ? Caption{item.label, item.category} : found->second;
    if (scaled) {
        result.detail = "10.2 cm · " + (isStrut(item.key) ? std::string("stackable") : result.detail);
    } else if (profile != family) {
        result.name = "Gray " + result.name;
    } else if (family != item.key) {
        result.detail += " · R38";
    }
    return result;
}

void Sandbox::drawMenu(Frame& out, double width, double height) const {
    Paint p{out};
    const bool help = panel == Panel::Help, list = typing();
    const auto* picked = state.get(selected);
    const int count = int(options.size()), first = row / pageSize * pageSize;
    const int pages = std::max(1, (count + pageSize - 1) / pageSize);
    // Keep the search field still as the results change. A two-item train
    // tote has its own shallow tray with a larger preview of each vehicle.
    const bool trainTray = list && group == "trains" && count <= 2;
    // Collapse unused rows in short result lists, but keep page controls
    // fixed across a multi-page catalogue, including its final page.
    constexpr double gridHeight = 711, rowPitch = 155;
    const int cardRows = (std::min(count, pageSize) + columns - 1) / columns;
    const double listHeight = trainTray || !count ? 468 : gridHeight - (pageSize / columns - cardRows) * rowPitch;
    const double w = list ? 964 : help ? 852 : 448;
    const double h = list ? listHeight : help ? 660 : 158 + 50 * count;
    const double x = (width - w) / 2, y = (height - (list ? gridHeight : h)) / 2;
    const auto hovered = [&](UiAction action, int index = 0) {
        return hover && hover->action == action && hover->index == index;
    };
    auto target = [&](double a, double b, double dx, double dy, UiAction action, int index = 0) {
        out.controls.push_back({a, b, dx, dy, action, index});
    };
    p.box(0, 0, width, height, 0x102423, 0, .40);
    p.shadow(x, y, w, h, 22);
    p.box(x, y, w, h, paper, 22);
    p.box(x, y, w, 87, deep, 22);
    p.box(x, y + 48, w, 39, deep);
    std::string heading = help ? "Controls" : "Playroom";
    if (list) {
        heading = group == "library"      ? "Stored objects"
                  : group == "track"      ? "Track tote"
                  : group == "trains"     ? "Train tote"
                  : group == "structures" ? "Structure tote"
                  : group == "room"       ? "Room & toys"
                                          : "Toy catalogue";
    } else if (!help) {
        if (!marked.empty()) {
            heading = std::to_string(marked.size()) + " selected";
        } else if (picked) {
            heading = describe(catalogue.at(picked->key)).name;
        } else if (selected == -1) {
            heading = "Cupboard";
        }
    }
    const auto tote = catalogue.find("bin." + group);
    const Item* badge = list && tote != catalogue.end()              ? &tote->second
                        : !list && !help && marked.empty() && picked ? &catalogue.at(picked->key)
                                                                     : nullptr;
    if (badge) {
        p.box(x + 21, y + 15, 57, 57, cream, 14);
        p.icon(x + 25, y + 19, 49, *badge);
    } else {
        p.mark(x + 29, y + 30);
    }
    const double title = x + (badge ? 94 : 81);
    p.label(title, y + 23, (list ? x + 448 : x + w - 83) - title, 40, heading, cream, true);
    const double close = x + w - 64;
    p.box(close, y + 23, 41, 41, hovered(UiAction::Close) ? jade : 0x315552, 21);
    p.center(close, y + 26, 41, 33, "×", white, false);
    target(close, y + 23, 41, 41, UiAction::Close);
    if (help) {
        auto section = [&](double a, double b, const std::string& titleText,
                           std::initializer_list<std::pair<const char*, const char*>> rows) {
            p.label(a, b, 356, 26, titleText, jade, true);
            b += 38;
            for (const auto& [key, action] : rows) {
                p.box(a, b, 118, 29, 0xe2e8db, 6);
                p.center(a + 4, b + 4, 110, 21, key, spruce);
                p.label(a + 133, b + 3, 242, 22, action, deep);
                b += 35;
            }
        };
        section(x + 32, y + 111, "Explore",
                {{"WASD", "Move · Alt to run"},
                 {"C", "Crouch or stand"},
                 {"B", "Toggle build camera"},
                 {"Space / C", "Fly up or down"},
                 {"E", "Use or pick up"},
                 {"Right click", "Object actions"}});
        section(x + 440, y + 111, "Build",
                {{"Click", "Place · Shift to repeat"},
                 {"Q / R", "Rotate · X flips ramps"},
                 {"Wheel", "Adjust reach"},
                 {"Arrows", "Nudge · Shift for precision"},
                 {"PgUp / PgDn", "Raise or lower"},
                 {"G / M", "Grid or magnet"}});
        section(x + 32, y + 376, "Toys & layouts",
                {{"Tab / L", "Catalogue or storage"},
                 {"Ctrl + click", "Select items · E to move"},
                 {"Ctrl + C / V", "Copy or paste"},
                 {"Ctrl + D / Del", "Duplicate or store"},
                 {"Ctrl + Z / Y", "Undo or redo"},
                 {sessionOnly ? "Esc" : "F5 / F9", sessionOnly ? "Pause or cancel" : "Save or load  ·  [ ] slot"}});
        section(x + 440, y + 376, "Railway",
                {{"F / Shift + F", "Extend from either end"},
                 {"1–0", "Quick picks · track & trains"},
                 {"Ctrl Shift click", "Select train or rail line"},
                 {"T / X", "Motor or reverse"},
                 {"Wheel / − +", "Change speed"},
                 {"K / V", "Couple or cycle camera"}});
        return;
    }

    if (!list) {
        double b = y + 103;
        for (int i = 0; i < count; ++i, b += 50) {
            const bool activeRow = row == i;
            p.box(x + 14, b, w - 28, 46, activeRow ? spruce : white, 10);
            p.box(x + 25, b + 8, 30, 30, activeRow ? gold : paper, 7);
            p.center(x + 25, b + 11, 30, 24, std::to_string(i + 1), deep);
            p.label(x + 70, b + 10, w - 100, 26, options[i].label, activeRow ? cream : deep, activeRow);
            target(x + 14, b, w - 28, 46, UiAction::Choose, i);
        }
        p.center(x, y + h - 38, w, 20, "Click to choose     ·     Esc to close", muted, false);
        return;
    }

    const double bar = x + w - 451;
    p.box(bar, y + 21, 371, 45, 0x30504d, 12);
    p.box(bar + 16, y + 34, 15, 15, mint, 8);
    p.box(bar + 18, y + 36, 11, 11, 0x30504d, 6);
    for (int i = 0; i < 6; ++i) {
        p.box(bar + 28 + i, y + 46 + i, 2.5, 2.5, mint, 1.);
    }
    p.label(bar + 46, y + 31, 280, 24, filter.empty() ? "Type to search" : filter + "|",
            filter.empty() ? 0xc4d9cc : white);
    if (!filter.empty()) {
        p.center(bar + 328, y + 29, 42, 28, "×", hovered(UiAction::Clear) ? gold : white);
        target(bar + 328, y + 21, 43, 45, UiAction::Clear);
    }
    constexpr const char* names[] = {"All", "Track", "Trains", "Structures", "Room & toys", "Stored"};
    const double tabWidth = (w - 48) / categories.size();
    for (int i = 0; i < int(categories.size()); ++i) {
        const double a = x + 24 + i * tabWidth;
        const bool activeTab = categories[i] == group;
        if (activeTab || hovered(UiAction::Category, i)) {
            p.box(a, y + 102, tabWidth - 4, 41, activeTab ? jade : 0xe4dece, 11);
        }
        p.center(a, y + 111, tabWidth - 4, 23, names[i], activeTab ? white : muted);
        target(a, y + 102, tabWidth - 4, 41, UiAction::Category, i);
    }
    const double checkX = x + w - 320, checkY = y + 154;
    const bool overCheck = hovered(UiAction::ToggleMetricSupports);
    p.box(x + 24, checkY + 10, checkX - x - 40, 1, line);
    p.box(checkX, checkY, 22, 22, showMetricSupports || overCheck ? jade : muted, 5);
    if (showMetricSupports) {
        // Use the same check mark on renderers with and without symbol fonts.
        for (int i = 0; i <= 4; ++i) {
            p.box(checkX + 4 + i, checkY + 9 + i, 3, 3, white, 1.5);
        }
        for (int i = 1; i <= 8; ++i) {
            p.box(checkX + 8 + i, checkY + 13 - i, 3, 3, white, 1.5);
        }
    } else {
        p.box(checkX + 2, checkY + 2, 18, 18, white, 3);
    }
    p.label(checkX + 30, checkY, 266, 22, "Show 10.2cm supported objects", overCheck ? jade : deep);
    target(checkX - 5, checkY - 7, 301, 36, UiAction::ToggleMetricSupports);
    if (!count) {
        const bool storage = group == "library" && filter.empty() && showMetricSupports;
        const double middle = y + (h + 137) / 2;
        if (auto bin = catalogue.find("bin.misc"); bin != catalogue.end()) {
            p.icon(x + w / 2 - 53, middle - 99, 106, bin->second);
        }
        p.center(x, middle + 13, w, 32, storage ? "Nothing in storage yet" : "No matching toys", deep);
        p.center(x, middle + 55, w, 23,
                 storage ? "Aim at an object and press Delete to store it."
                         : "Check the filters or try another category.",
                 muted, false);
    }
    const double cardW = trainTray ? 451 : 296, cardH = trainTray ? 202 : 144;
    for (int i = first; i < std::min(count, first + pageSize); ++i) {
        const int local = i - first;
        const auto& choice = options[i];
        const Item& item = catalogue.at(choice.action);
        const bool focusCard = row == i;
        const double origin = count < columns ? (w - count * cardW - (count - 1) * 14) / 2 : 24;
        const double a = x + origin + (local % columns) * (cardW + 14);
        const double b = y + 188 + (local / columns) * rowPitch;
        p.box(a, b + 2, cardW, cardH, 0x6b4a1f, 15, .12);
        p.box(a, b, cardW, cardH, focusCard ? amber : line, 15);
        const int inset = focusCard ? 3 : 1;
        p.box(a + inset, b + inset, cardW - 2 * inset, cardH - 2 * inset, focusCard ? pale : white, 15 - inset);
        const double size = trainTray ? 170 : 108;
        p.icon(a + (trainTray ? 25 : 12), b + (cardH - size) / 2 + 3, size, item);
        p.box(a + 10, b + 10, 24, 24, focusCard ? spruce : 0xe9eadf, 7);
        p.center(a + 10, b + 11, 24, 21, std::to_string(local + 1), focusCard ? white : muted);
        const auto caption = describe(item);
        const double left = a + (trainTray ? 212 : 131), span = a + cardW - left - 11;
        const double mid = b + cardH / 2;
        p.label(left, mid - 28, span, trainTray ? 30 : 25, caption.name, deep, true);
        p.label(left, mid + 5, span, 20, choice.id ? "Stored  #" + std::to_string(choice.id) : caption.detail,
                muted);
        target(a, b, cardW, cardH, UiAction::Choose, i);
    }
    const double footer = y + h - 46;
    if (toastTime > 0) {
        p.label(x + 27, footer, 608, 24, toast, 0x8c3f17, true);
    } else if (count) {
        const int visible = std::min(pageSize, count - first);
        const std::string keys = visible == 1 ? "1" : "1–" + std::to_string(visible);
        p.label(x + 27, footer, 640, 21,
                "Click or press " + keys + " to take a toy     ·     Arrows to browse     ·     Esc to close",
                muted);
    }
    if (pages > 1) {
        const double right = x + w - 24;
        p.center(right - 129, footer - 1, 83, 24,
                 std::to_string(first / pageSize + 1) + "  /  " + std::to_string(pages), deep);
        for (int side : {0, 1}) {
            const bool enabled = side ? first + pageSize < count : first != 0;
            const auto action = side ? UiAction::Next : UiAction::Previous;
            const double a = right - (side ? 42 : 175);
            p.box(a, footer - 8, 42, 38, enabled ? (hovered(action) ? jade : spruce) : line, 11);
            p.center(a, footer - 8, 42, 35, side ? "›" : "‹", enabled ? cream : muted);
            if (enabled) {
                target(a, footer - 8, 42, 38, action);
            }
        }
    } else {
        p.label(x + w - 200, footer, 174, 22, std::to_string(count) + (count == 1 ? " item" : " items"), jade,
                true, Align::Right);
    }
}

void Sandbox::hud(Frame& out, double width, double height) const {
    if (menuOpen()) {
        drawMenu(out, width, height);
        return;
    }
    Paint p{out};
    const double cx = width / 2, cy = height / 2;
    const std::string mode = driving()    ? "Driving"
                             : watch == 1 ? "Following"
                             : watch == 2 ? "In the cab"
                             : fly        ? "Build camera"
                             : crouched   ? "Crouching"
                                          : "Playroom";
    const double badge = fly && !watch ? 269 : 242;
    p.box(24, 26, badge, 54, deep, 15, .22);
    p.box(24, 23, badge, 54, deep, 15, .96);
    p.mark(41, 37);
    p.label(88, 36, badge - 154, 27, mode, cream, true);
    p.box(badge - 57, 34, 69, 32, 0x30544f, 9);
    p.center(badge - 57, 39, 69, 21, sessionOnly ? "Web" : "Slot " + std::to_string(saveSlot), gold);
    if (!watch) {
        unsigned tint = holding() ? (ghost.valid ? mint : 0xff725e) : white;
        p.box(cx - 3, cy - 3, 6, 6, deep, 3, .88);
        p.box(cx - 2, cy - 2, 4, 4, tint, 2);
        for (int i : {-1, 1}) {
            p.box(cx + 9 * i - 3, cy - 1, 6, 2, tint, 1);
            p.box(cx - 1, cy + 9 * i - 3, 2, 6, tint, 1);
        }
    }
    if (toastTime > 0) {
        const double w = std::min(width - 60, toast.size() * 9. + 50);
        p.box(cx - w / 2, 94, w, 42, deep, 13, .94);
        p.center(cx - w / 2 + 16, 103, w - 32, 24, toast, cream, false);
    }

    const auto hit = watch ? Hit{} : focus();
    const Object* o = state.get(hit.id ? hit.id : selected);
    const Item* item = nullptr;
    std::string title, status;
    unsigned accent = mint;
    struct Hint {
        std::string key, action;
        double keyWidth() const { return std::max(26., 14. + key.size() * 9.); }
        double width() const { return keyWidth() + 9 + action.size() * 9. + 16; }
    };
    std::vector<Hint> hints;
    if (holding()) {
        item = &catalogue.at(ghost.object.key);
        title = describe(*item).name;
        if (railFamily(item->key) != item->key) {
            title += " · R38";
        }
        if (!paste.empty()) {
            title = std::string(moveSource.empty() ? "Paste " : "Move ") + std::to_string(paste.size()) + (paste.size() == 1 ? " item" : " items");
        }
        status = ghost.valid ? (ghost.platform                      ? "Joint + platform"
                                : ghost.joint                       ? "Snapped · Joint"
                                : ghost.alignedToTrack              ? "Over track"
                                : ghost.connections || ghost.seated ? "Snapped"
                                                                    : "Ready")
                             : ghost.reason;
        if (ghost.valid && cargoDestination) {
            status = cargoDestination == cargoSource                      ? "Return crate"
                     : cargoTruck(state.objects.at(cargoDestination).key) ? "Load truck"
                                                                          : "Drop down chute";
        }
        if (ghost.valid && paste.empty() && canFlipTrack(ghost.object.key) && ghost.connections) {
            status += isIncline(ghost.object.key) ? (flipped ? " · Down" : " · Up") : (flipped ? " · Left" : " · Right");
        }
        if (grid) {
            status += "  ·  Grid";
        }
        if (!magnet && (ghost.object.rail() || ghost.object.strut())) {
            status += "  ·  Free";
        }
        accent = ghost.valid ? mint : 0xffa688;
        hints = {{"LMB", "Place"},
                 {"Q R", ghost.object.vehicle() && !ghost.object.onFloor() ? "Flip" : "Rotate"},
                 {"Wheel", "Reach"}};
        if (paste.empty() && canFlipTrack(ghost.object.key)) {
            hints.push_back({"X", isIncline(ghost.object.key) ? (flipped ? "Climb" : "Descend") : "Flip"});
        }
        if (ghost.valid && cargoTruck(ghost.object.key)) {
            status = ghost.object.onFloor() ? "Floor" : "On track";
        }
        if ((ghost.object.rail() && !groundOnly(ghost.object.key)) || ghost.object.strut()) {
            hints.push_back({"PgUp/Dn", "Height"});
        }
        if (paste.empty() && !cargoSource && !ghost.object.id) {
            hints.push_back({"Shift + LMB", "Repeat"});
        }
        hints.push_back({"RMB", "Cancel"});
    } else if (!marked.empty()) {
        title = std::to_string(marked.size()) + " selected";
        status = "Ctrl + click to toggle";
        hints = {{"E", "Move"}, {"Ctrl C", "Copy"}, {"Ctrl V", "Paste"}, {"Ctrl D", "Duplicate"},
                 {"Del", "Store"},   {"RMB", "Actions"},  {"Esc", "Clear"}};
    } else if (hit.id == -1) {
        title = "Cupboard";
        status = state.open ? "Open" : "Closed";
        hints = {{"E", state.open ? "Close door" : "Open door"},
                 {fly ? "Space / C" : "C", fly        ? "Up / down"
                                           : crouched ? "Stand"
                                                      : "Crouch"},
                 {"B", fly ? "Walk" : "Build camera"}};
    } else if (o) {
        item = &catalogue.at(o->key);
        title = describe(*item).name;
        if (railFamily(item->key) != item->key) {
            title += " · R38";
        }
        if (o->vehicle()) {
            const auto* motor = o;
            while (motor && motor->parent) {
                motor = state.get(motor->parent);
            }
            if (driving()) {
                status = std::string(o->onFloor() ? "Floor" : "On track") + "  ·  " +
                         std::to_string(std::lround(driveSpeed)) + " cm/s";
                hints = {{"W S", "Drive / reverse"},
                         {"Shift", "Slow"},
                         {"Alt", "Fast"},
                         {"V", "Camera"},
                         {"Esc", "Park"}};
                hints.insert(hints.begin() + 1, o->onFloor() ? Hint{"A D", "Steer"} : Hint{"T", "Auto motor"});
            } else if (o->onFloor()) {
                status = "Parked";
                hints = {{"M", "Drive"}, {"RMB", "Options"}};
            } else if (motor && motor->motor()) {
                status = motor->running ? "Running" : "Stopped";
                if (motor->running) {
                    const double grade = graph.sample(motor->at).tangent.z * (motor->speed < 0 ? -1 : 1);
                    if (std::abs(grade) > .035) {
                        status = grade > 0 ? "Climbing" : "Downhill";
                    } else if (motor->speedBias > 1.) {
                        status = "Coasting";
                    }
                }
                const double speed = motor->running ? motor->travelSpeed() : motor->speed;
                status += "  ·  " + std::to_string(std::lround(speed)) + " cm/s";
                if (!motor->running) {
                    accent = gold;
                }
                hints = {{"T", motor->running ? "Stop" : "Start"},
                         {"X", "Reverse"},
                         {watch || hit.id ? "Wheel" : "+ / -", "Speed"},
                         {"K", o->parent ? "Uncouple" : "Couple"},
                         {"V", "Camera"}};
                if (cargoTruck(motor->key)) {
                    hints.insert(hints.begin(), {"M", "Drive"});
                }
                if (watch) {
                    hints.push_back({"Esc", "Exit"});
                }
            } else {
                status = "Uncoupled";
                hints = {{"K", "Couple"}, {"RMB", "Options"}, {"Del", "Store"}};
            }
            if (hit.id && !watch) {
                hints.push_back({"E", "Pick up"});
                if (o->key == "alpine.truck" && !o->onFloor()) {
                    hints.push_back({"RMB", "Unload"});
                }
                hints.push_back({"Ctrl Shift click", "Whole train"});
            }
        } else {
            status = hit.id ? (o->rail() ? "Ctrl + Shift + click · Line" : "Ctrl + click to select") : "Selected";
            if (isThreeWay(o->key)) {
                status = std::string("Route · ") + forkRoutes[o->branch];
            }
            if (hit.id) {
                hints.push_back({"E", alpineCurl(o->key) ? (o->key == "alpine.end" ? "Open end" : "Close end")
                                      : mountainBase(o->key) && carriesCrate(o->key)    ? "Take crate"
                                      : o->bin()                                        ? "Open tote"
                                      : o->rail() && rails().at(o->key).switchPort >= 0 ? "Switch route"
                                                                                        : "Pick up"});
            }
            if (o->strut() || o->rail() || mountainBase(o->key)) {
                if (hit.id && (o->strut() ? selected : lastTrack) != o->id) {
                    hints.push_back({"LMB", "Select"});
                } else {
                    hints.push_back({"F", o->strut() ? "Stack" : "Extend"});
                }
            }
            if (hit.id) {
                hints.push_back({"RMB", "Options"});
            }
            hints.push_back({"Del", "Store"});
            hints.push_back({"Tab", "Catalogue"});
        }
    } else {
        hints = {{"E", "Interact"},
                 {fly ? "Space / C" : "C", fly        ? "Up / down"
                                           : crouched ? "Stand"
                                                      : "Crouch"},
                 {"B", fly ? "Walk" : "Build"},
                 {"Tab", "Catalogue"},
                 {"H", "Controls"}};
    }

    double content = 0;
    for (const auto& hint : hints) {
        content += hint.width();
    }
    const bool detail = !title.empty();
    const double inset = item ? 100 : 21;
    const double w = std::min(width - 40, inset + std::max(content - 16, detail ? 398. : 0.) + 21);
    const double h = detail ? 99 : 60;
    const double x = cx - w / 2, y = height - h - 23;
    p.box(x, y + 4, w, h, deep, 17, .22);
    p.box(x, y, w, h, deep, 17, .96);
    if (item) {
        p.box(x + 13, y + 13, 73, 73, cream, 13);
        p.icon(x + 16, y + 16, 67, *item);
    }
    const double left = x + inset, space = w - inset - 21;
    if (detail) {
        const double statusWidth = std::min(space * .52, status.size() * 9.6 + 10);
        p.label(left, y + 13, space - statusWidth - 11, 28, title, cream, true);
        p.label(left + space - statusWidth, y + 15, statusWidth, 24, status, accent, true, Align::Right);
        p.box(left, y + 48, space, 1, 0x476663);
    }
    const double keyY = y + (detail ? 60 : 17);
    double a = left;
    const double factor = space / (content - 16);
    for (const auto& hint : hints) {
        p.key(a, keyY, hint.keyWidth(), hint.key);
        const double textX = a + hint.keyWidth() + 7;
        a += hint.width() * factor;
        p.label(textX, keyY + 2, a - textX - 13, 22, hint.action, cream);
    }
}
} // namespace play
