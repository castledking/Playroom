#include "Sandbox.h"
#include <cctype>

namespace play {
namespace {
std::string lower(std::string s) {
    for (char& c : s) {
        c = char(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}
bool matches(const std::string& text, const std::string& query) {
    const auto name = lower(text);
    for (auto start = query.find_first_not_of(' '); start != std::string::npos;) {
        const auto end = query.find(' ', start);
        if (name.find(query.substr(start, end - start)) == std::string::npos) {
            return false;
        }
        start = query.find_first_not_of(' ', end);
    }
    return true;
}
// The hit may be the roof or a platform rather than the track surface.
int routeAt(const Object& piece, Vec3 hit) {
    const auto local = piece.pose.local(hit);
    if (mouldKey(piece.key) == "grand.hall") {
        return 0;
    }
    if (isTee(piece.key)) {
        return local.x > tightRadius * .75 ? 2 : int(local.y > 0);
    }
    if (isThreeWay(piece.key)) {
        if (local.x <= halfRun) {
            return piece.branch;
        }
        return std::abs(local.y) <= railWidth / 2 ? 0 : local.y < 0 ? 1 : 2;
    }
    if (mouldKey(piece.key) == "grand.station") {
        return local.z >= levelHeight(piece.key) - 1.1 ? 2 : (local.y > 0 ? 1 : 0);
    }
    if (isTower(piece.key) && local.z >= 2 * levelHeight(piece.key) - 1.1) {
        return 2;
    }
    if (tunnelHill(piece.key)) {
        return local.z >= levelHeight(piece.key) - 1.1 ? 1 : 0;
    }
    if (piece.key == "city" || railProfile(piece.key) == "crossing") {
        const double x = piece.key == "city" ? cityCrossingX : longRun / 2;
        return std::abs(local.y) > std::abs(local.x - x) ? 1 : 0;
    }
    return std::abs(local.x - towerHalfSpan) > std::abs(local.y) ? 1 : 0;
}
std::string actionName(const Object& o) {
    if (alpineCurl(o.key)) {
        return o.key == "alpine.end" ? "Open track connector" : "Close with end stop";
    }
    if (mountainBase(o.key) && carriesCrate(o.key)) {
        return "Take cargo crate";
    }
    if (o.bin()) {
        return "Browse toys";
    }
    if (o.onFloor()) {
        return "Drive truck";
    }
    if (o.motor()) {
        return o.running ? "Stop motor" : "Start motor";
    }
    if (o.carriage()) {
        return o.parent ? "Uncouple" : "Couple";
    }
    if (isTee(o.key)) {
        return o.branch & 1 ? "Stem to left" : "Stem to right";
    }
    if (railProfile(o.key) == "fork.y") {
        return o.branch ? "Set left" : "Set right";
    }
    if (o.rail() && rails().at(o.key).switchPort >= 0) {
        return o.branch ? "Set straight" : "Set branch";
    }
    return "Pick up";
}
} // namespace
void Sandbox::menu(Panel mode, const std::string& category) {
    hover.reset();
    panel = mode;
    group = category;
    filter.clear();
    row = 0;
    toastTime = 0;
    refreshOptions();
}
void Sandbox::refreshOptions() {
    options.clear();
    if (panel == Panel::Catalogue) {
        auto included = [&](const Item& item) {
            // Flat track shares both elevations, even when its length uses metric modules.
            const auto& key = item.key;
            if (!showMetricSupports && levelHeight(key) == metric::rise &&
                (isStrut(key) || isBridge(key) || isTower(key) || isIncline(key) || tunnelHill(key) ||
                 grandStation(key) || key == "alpine.hill")) {
                return false;
            }
            if (filter.empty()) {
                return true;
            }
            const auto caption = describe(item);
            // The original "short" and "long" keys now have different display names.
            const auto alias = straightSize(railProfile(key)) ? "" : key;
            return matches(item.label + " " + alias + " " + item.category + " " + caption.name + " " +
                               caption.detail,
                           filter);
        };
        if (group == "library") {
            for (auto& [id, o] : state.objects) {
                if (o.stored) {
                    const auto& item = catalogue.at(o.key);
                    if (included(item)) {
                        options.push_back({item.label + "   #" + std::to_string(id), o.key, id});
                    }
                }
            }
        } else {
            // Keep the old radius available to repair or extend migrated layouts.
            const bool legacy = std::any_of(state.objects.begin(), state.objects.end(), [](const auto& pair) {
                return railFamily(pair.second.key) != pair.second.key;
            });
            const bool classic = !showMetricSupports || classicHeights();
            for (const auto& [key, item] : catalogue) {
                // Internal states and retired moulds stay loadable in saved rooms.
                if (key == "mountain" || key == "mountain.base" || key == "mountain.tray" ||
                    key == "mountain.loaded" || key == "mountain.stop" || key == "alpine.summit" ||
                    alpineLodge(key) || key == "alpine.approach" || key == "alpine.extension" ||
                    key == "alpine.empty" || key == "alpine.curl" || key == "alpine.crate" ||
                    key == "alpine.ramp" || key == "mountain.ramp" || fittedStation(key)) {
                    continue;
                }
                if (!classic && !mountainRamp(key) && levelHeight(key) == railRise &&
                    (isBridge(key) || isIncline(key) || isTower(key) || tunnelHill(key) || grandStation(key) ||
                     key == "support" || key == "strut")) {
                    continue;
                }
                const bool roomItem = item.category != "track" && item.category != "trains" &&
                                      item.category != "structures";
                if ((!legacy && railFamily(key) != key) ||
                    (!group.empty() && (group == "room" ? !roomItem : item.category != group))) {
                    continue;
                }
                if (included(item)) {
                    options.push_back({item.label, key});
                }
            }
        }
        std::stable_sort(options.begin(), options.end(),
                         [](const Option& a, const Option& b) { return a.label < b.label; });
        // Keep the familiar nine-piece starter tray together in either finish.
        if (group == "track" || filter == "gray") {
            std::stable_partition(options.begin(), options.end(), [](const Option& item) {
                const auto profile = railProfile(item.action);
                return profile == "half" || profile == "short" || profile == "long" || profile == "curve" ||
                       profile == "left" || profile == "right" || profile == "crossing" ||
                       profile == "crossing.compact" || profile == "stop";
            });
            if (group == "track") {
                std::stable_partition(options.begin(), options.end(),
                                      [](const Option& item) { return !grayTrack(item.action); });
            }
        }
        if (!filter.empty()) {
            // Show all six matching lengths before junctions with a straight route.
            if (filter.find("straight") != std::string::npos) {
                std::stable_sort(options.begin(), options.end(), [](const Option& a, const Option& b) {
                    const auto* first = straightSize(railProfile(a.action));
                    const auto* second = straightSize(railProfile(b.action));
                    if (!first || !second) {
                        return first && !second;
                    }
                    if (grayTrack(a.action) != grayTrack(b.action)) {
                        return !grayTrack(a.action);
                    }
                    return first->run < second->run;
                });
            }
            // Prefer words in the display name to incidental category matches.
            std::stable_partition(options.begin(), options.end(),
                                  [&](const Option& item) { return matches(item.label, filter); });
            std::stable_partition(options.begin(), options.end(),
                                  [&](const Option& item) { return lower(item.label).starts_with(filter); });
            std::stable_partition(options.begin(), options.end(), [&](const Option& item) {
                return item.action == filter && !straightSize(railProfile(item.action));
            });
        }
    } else if (panel == Panel::Context) {
        if (!marked.empty()) {
            options.push_back({"Copy selection", "copy"});
            options.push_back({"Duplicate selection", "duplicateGroup"});
            options.push_back({"Return selection to storage", "delete"});
            options.push_back({"Move selection", "e"});
            options.push_back({"Clear selection", "escape"});
        } else if (selected == -1) {
            options.push_back({state.open ? "Close the door" : "Open the door", "use"});
        } else if (const auto* o = state.get(selected)) {
            const std::string primary = actionName(*o);
            if (isThreeWay(o->key)) {
                for (int i : {1, 0, 2}) {
                    if (i != o->branch) {
                        options.push_back({std::string("Route ") + lower(forkRoutes[i]), "route", i});
                    }
                }
            } else {
                options.push_back({primary, "use"});
            }
            if (o->key == "alpine.truck") {
                options.push_back({"Take cargo crate", "cargo"});
            }
            if (cargoTruck(o->key) && !o->onFloor()) {
                options.push_back({"Drive truck", "drive"});
            }
            if (o->motor() && !o->onFloor()) {
                options.push_back({"Reverse direction", "x"});
                options.push_back({"Couple or release last car", "k"});
                options.push_back({"Ride along", "v"});
            }
            if (primary != "Pick up") {
                options.push_back({"Pick up", "move"});
            }
            const auto profile = railProfile(o->key);
            if (railFamily(o->key) == o->key && (profile == "left" || profile == "right" || isBridge(o->key))) {
                options.push_back({isBridge(o->key) ? "Swap for switch" : "Swap for Y switch", "swap"});
            } else if (profile == "fork.y") {
                options.push_back({"Swap for 3-way fork", "swap"});
            }
            if (isThreeWay(o->key)) {
                for (int i : {1, 0, 2}) {
                    options.push_back({std::string("Build from ") + lower(forkRoutes[i]), "path", i});
                }
            } else if (isTee(o->key)) {
                options.push_back({o->branch & 2 ? "Left arm across" : "Left arm to stem", "points", 1});
                options.push_back({o->branch & 4 ? "Right arm across" : "Right arm to stem", "points", 2});
                options.push_back({"Build from left curve", "path", 0});
                options.push_back({"Build from right curve", "path", 1});
                options.push_back({"Build across junction", "path", 2});
            } else if (isTower(o->key)) {
                options.push_back({"Middle track across arch", "path", 0});
                options.push_back({"Middle track along arch", "path", 1});
                options.push_back({"Build from top arch", "path", 2});
            } else if (tunnelHill(o->key)) {
                options.push_back({"Build from lower track", "path", 0});
                options.push_back({"Build from upper track", "path", 1});
            } else if (grandStation(o->key)) {
                if (fittedStation(o->key)) {
                    options.push_back({"Build from platform 1", "path", 0});
                    options.push_back({"Build from platform 2", "path", 1});
                } else {
                    options.push_back({"Fit all 3 lower tracks", "fit"});
                }
                options.push_back({"Build from upper track", "path", fittedStation(o->key) ? 2 : 0});
            } else if (o->key == "city") {
                options.push_back({"Build through the arch", "path", 0});
                options.push_back({"Build across the plaza", "path", 1});
            } else if (selectablePaths(o->key)) {
                const int across = railProfile(o->key) == "crossing" ? 1 : 0;
                options.push_back({"Build across crossing", "path", across});
                options.push_back({"Build along crossing", "path", 1 - across});
            } else if (mountainBase(o->key)) {
                options.push_back({"Add green end stop", "extend"});
                options.push_back({"Fit mountain ramp", "approach"});
            } else if (o->key == "mountain") {
                options.push_back({"Detach summit track", "summit"});
            } else if (o->rail()) {
                options.push_back({"Extend this track", "extend"});
            }
            options.push_back({"Duplicate", "duplicate"});
            options.push_back({"Return to storage", "store"});
        } else {
            if (!clipboard.empty()) {
                options.push_back({"Paste", "paste"});
            }
            options.push_back({"Object catalogue", "browse"});
            options.push_back({"Removed objects", "library"});
            options.push_back({fly ? "Return to player" : "Building camera", "b"});
            options.push_back({"Controls", "h"});
        }
    }
}

void Sandbox::choose(int index) {
    if (index < 0 || index >= int(options.size())) {
        return;
    }
    const Option choice = options[index];
    const bool catalogueChoice = typing();
    if (catalogueChoice) {
        retrieve(choice.action, choice.id);
        return;
    }
    panel = Panel::None;
    const auto* o = state.get(selected);
    if (choice.action == "copy" || choice.action == "duplicateGroup") {
        if (copySelection() && choice.action == "duplicateGroup") {
            beginPaste();
        }
    } else if (choice.action == "paste") {
        beginPaste();
    } else if (choice.action == "use") {
        if (o && o->carriage()) {
            couple(selected);
        } else {
            operate(selected);
        }
    } else if (choice.action == "drive") {
        startDriving(selected);
    } else if (choice.action == "cargo") {
        takeCargo(selected);
    } else if (choice.action == "points") {
        togglePoints(selected, choice.id);
    } else if (choice.action == "route" && o && isThreeWay(o->key)) {
        setPoints(*active(selected), choice.id);
    } else if (choice.action == "fit") {
        fitPlatforms(selected);
    } else if (choice.action == "swap") {
        swapTurnout(selected);
    } else if (choice.action == "move" && o) {
        retrieve(o->key, selected);
    } else if (choice.action == "duplicate" && o) {
        retrieve(o->key);
    } else if (choice.action == "store") {
        store(selected);
    } else if (choice.action == "path" && o) {
        selectPath(*o, choice.id);
    } else if (choice.action == "summit") {
        releaseSummit(selected);
    } else if (choice.action == "extend" || choice.action == "approach") {
        lastTrack = selected;
        extend(choice.action == "approach");
    } else if (choice.action == "browse") {
        menu(Panel::Catalogue);
    } else if (choice.action == "library") {
        menu(Panel::Catalogue, "library");
    } else {
        press(choice.action);
    }
}

void Sandbox::page(int step) {
    if (!options.empty()) {
        const int last = int(options.size()) - 1;
        const int next = std::clamp(row / pageSize + step, 0, last / pageSize);
        row = std::min(last, next * pageSize + row % pageSize);
    }
}

void Sandbox::category(int index) {
    menu(Panel::Catalogue, categories.at(index));
}

void Sandbox::pointer(double x, double y, double aspect, bool click) {
    if (!menuOpen() || !(aspect > 0) || !std::isfinite(aspect)) {
        return;
    }
    // Build the same hit regions used for drawing. This also works between
    // frames, e.g. a scroll followed by a click within one input tick.
    Frame frame;
    const double scale = hudScale(aspect, 1.);
    drawMenu(frame, aspect / scale, 1. / scale);
    x *= aspect / scale;
    y /= scale;
    hover.reset();
    for (const auto& region : frame.controls) {
        if (x < region.x || y < region.y || x >= region.x + region.w || y >= region.y + region.h) {
            continue;
        }
        hover = region;
        if (region.action == UiAction::Choose) {
            row = region.index;
        }
        if (!click) {
            return;
        }
        switch (region.action) {
        case UiAction::Choose: choose(row); break;
        case UiAction::Close: panel = Panel::None; break;
        case UiAction::Clear:
            filter.clear();
            row = 0;
            refreshOptions();
            break;
        case UiAction::Previous: page(-1); break;
        case UiAction::Next: page(1); break;
        case UiAction::Category: category(region.index); break;
        case UiAction::ToggleMetricSupports:
            showMetricSupports = !showMetricSupports;
            row = 0;
            refreshOptions();
            break;
        }
        return;
    }
}

void Sandbox::panelInput(const std::string& key) {
    if (key == "escape" || key == "rmb" || key == "tab" ||
        (panel == Panel::Help && (key == "h" || key == "enter" || key == "lmb"))) {
        panel = Panel::None;
        return;
    }
    if (panel == Panel::Help) {
        return;
    }
    hover.reset();
    const int count = int(options.size());
    const int stride = typing() && count > columns ? columns : 1;
    if (key == "enter" || key == "lmb") {
        choose(row);
    } else if (key == "left" || key == "right" || key == "wheelup" || key == "wheeldown") {
        const int step = key == "left" || key == "wheelup" ? -1 : 1;
        row = count ? (row + count + step) % count : 0;
    } else if (count && (key == "up" || key == "down")) {
        // Wrap within the highlighted column, even on a partial last row.
        const int column = row % stride;
        if (key == "up") {
            row = row < stride ? column + (count - 1 - column) / stride * stride : row - stride;
        } else {
            row = row + stride < count ? row + stride : column;
        }
    } else if (key == "home" || key == "end") {
        row = key == "home" ? 0 : std::max(0, count - 1);
    } else if (key == "pageup" || key == "pagedown") {
        page(key == "pageup" ? -1 : 1);
    } else if (typing() && (key == "leftbracket" || key == "rightbracket")) {
        const int current = int(std::find(categories.begin(), categories.end(), group) - categories.begin());
        const int n = int(categories.size());
        category((current + n + (key == "leftbracket" ? -1 : 1)) % n);
    } else if (key.size() == 1 && key[0] >= '1' && key[0] <= '9') {
        choose(row / pageSize * pageSize + key[0] - '1');
    } else if (typing()) {
        if (key == "backspace" && !filter.empty()) {
            filter.pop_back();
        } else if (filter.size() < 28 && key == "space") {
            filter += " ";
        } else if (filter.size() < 28 && key.size() == 1 && key[0] >= 'a' && key[0] <= 'z') {
            filter += key;
        } else {
            return;
        }
        row = 0;
        refreshOptions();
    }
}

void Sandbox::press(const std::string& key, bool ctrl, bool shift) {
    if (panel != Panel::None) {
        panelInput(key);
        return;
    }
    if (driving()) {
        if (key == "escape" || key == "m") {
            watch = 0;
            ++edits;
            notice("Truck parked     /     M  drive again");
        } else if (key == "v") {
            watch = watch == driveChase ? driveCab : driveChase;
        } else if (key == "t") {
            if (const auto* truck = state.get(selected); truck && !truck->onFloor()) {
                watch = 1;
                operate(selected);
            } else {
                notice("Drive onto a floor ramp first");
            }
        }
        return;
    }
    if (key == "escape") {
        if (holding()) {
            clearHand();
        } else if (watch) {
            watch = 0;
        } else {
            clearMarks();
            selected = 0;
            toastTime = 0;
        }
        return;
    }
    if (ctrl && (key == "z" || key == "y")) {
        undo(key == "y" || shift);
        return;
    }
    if (ctrl && (key == "c" || key == "v" || (key == "d" && !marked.empty()))) {
        if (holding()) {
            return;
        }
        if (key == "v") {
            beginPaste();
        } else if (copySelection() && key == "d") {
            beginPaste();
        }
        return;
    }
    if (key == "tab" || key == "l") {
        menu(Panel::Catalogue, key == "l" ? "library" : "");
        return;
    }
    if (key == "h") {
        menu(Panel::Help);
        return;
    }
    if (key == "b") {
        watch = 0;
        fly = !fly;
        if (!fly) {
            if (walkView) {
                view = *walkView;
                walkView.reset();
            }
            view.pos = feet + Vec3{0, 0, crouched ? 94. : 159.};
        }
        notice(fly ? "Building camera     /     Space  rise     C  descend" : "Back on foot");
        return;
    }
    if (key == "c" && !fly) {
        if (!crouched || canStand(feet, 174, doorYaw)) {
            crouched = !crouched;
        } else {
            notice("Low ceiling");
        }
        return;
    }
    if (key == "g") {
        grid = !grid;
        notice(grid ? "5 cm grid on" : "Grid off");
    }
    if (!sessionOnly && (key == "leftbracket" || key == "rightbracket")) {
        saveSlot = (saveSlot + (key == "leftbracket" ? 7 : 9)) % 9 + 1;
        notice("Layout " + std::to_string(saveSlot) + "     /     F5  save     F9  load");
        return;
    }
    if (key == "f") {
        toastTime = 0;
        if (!extend(shift) && !toastTime) {
            notice("No free exit here");
        }
        return;
    }
    if (key.size() == 1 && key[0] >= '0' && key[0] <= '9') {
        static const char* quick[] = {"bridge.blue", "curve", "short", "long",  "engine",
                                      "car",         "half",  "tower", "strut", "bridge.red"};
        const int slot = key[0] - '0';
        const bool raised = slot == 0 || slot >= 7;
        const auto* support = state.get(selected);
        const bool onPlatform = slot == 8 && support && support->strut() && levelHeight(support->key) != railRise;
        retrieve(raised && (onPlatform || !classicHeights()) ? std::string("metric.") + quick[slot] : quick[slot]);
        return;
    }
    if (holding()) {
        if (key == "lmb" || key == "enter") {
            const auto held = ghost.object;
            const bool repeat = shift && !cargoSource && paste.empty() && !held.id;
            const double angle = spin, distance = reach, height = raise;
            const bool snap = magnet, reverse = flipped;
            if (place() && repeat && retrieve(held.key)) {
                spin = angle;
                reach = distance;
                raise = height;
                magnet = snap;
                flipped = reverse;
                project();
            }
            return;
        }
        if (key == "rmb") {
            clearHand();
            return;
        }
        if (key == "delete") {
            if (ghost.object.id) {
                store(ghost.object.id);
            } else {
                clearHand();
            }
            return;
        }
        const double step = shift ? .2 : 1.;
        if (key == "x" && paste.empty() && canFlipTrack(ghost.object.key)) {
            flipped = !flipped;
        }
        if (key == "m") {
            magnet = !magnet;
        }
        if (key == "q" || key == "r") {
            const double turn = ghost.object.vehicle() && !ghost.object.onFloor() ? 180. : (shift ? 1. : 15.);
            spin = std::remainder(spin + (key == "q" ? -turn : turn), 360.);
        }
        if (key == "wheelup" || key == "wheeldown") {
            reach = std::clamp(reach + (key == "wheelup" ? 1 : -1) * (shift ? 1. : 12.), -280., 280.);
        }
        if (key == "up") {
            nudge.x += step;
        }
        if (key == "down") {
            nudge.x -= step;
        }
        if (key == "left") {
            nudge.y -= step;
        }
        if (key == "right") {
            nudge.y += step;
        }
        if (key == "pageup" || key == "pagedown") {
            const auto& held = ghost.object;
            const bool classic =
                (!held.rail() && !held.strut()) || (levelHeight(held.key) == railRise && classicHeights());
            const double stepZ = shift ? 1. : (classic ? railRise : metric::rise);
            raise = std::clamp(raise + (key == "pageup" ? stepZ : -stepZ), -200., 200.);
        }
        if (key == "home") {
            reach = raise = 0;
            nudge = {};
        }
        project();
        return;
    }
    const Hit hit = focus();
    const Id aim = hit.id;
    if (ctrl && key == "lmb") {
        if (shift) {
            selectLine(aim);
        } else {
            toggleMark(aim);
        }
        return;
    }
    if (key == "rmb") {
        if (marked.empty()) {
            selected = aim;
            pivot = 0;
        }
        watch = 0;
        menu(Panel::Context);
        return;
    }
    if (key == "e" && !marked.empty()) {
        beginMove();
        return;
    }
    if (key == "lmb" || key == "e") {
        watch = 0;
        clearMarks();
        selected = aim;
        if (key == "lmb" && aim > 0) {
            pivot = aim;
        }
        if (const auto* o = state.get(aim); o && (o->rail() || mountainBase(o->key))) {
            lastTrack = aim;
            if (selectablePaths(o->key)) {
                selectPath(*o, routeAt(*o, hit.pos));
            }
        }
        if (key == "e" || aim == -1) {
            if (const auto* o = state.get(aim); o && o->vehicle()) {
                retrieve(o->key, aim);
            } else if (o && isTee(o->key)) {
                const auto& ports = rails().at(o->key).ports;
                const auto local = o->pose.local(hit.pos);
                const auto nearest =
                    std::min_element(ports.begin(), ports.end(), [&](const Port& a, const Port& b) {
                        return (a.pos - local).length() < (b.pos - local).length();
                    });
                togglePoints(aim, int(nearest - ports.begin()));
            } else {
                operate(aim);
            }
        }
        return;
    }
    const Id target = watch ? selected : (aim ? aim : selected);
    if (key == "delete") {
        if (!marked.empty()) {
            storeMany(marked);
        } else {
            store(target);
        }
        return;
    }
    if (ctrl && key == "d") {
        if (const auto* o = state.get(target)) {
            retrieve(o->key);
        }
        return;
    }
    if (key == "k") {
        if (auto* o = active(target); o && o->vehicle()) {
            couple(target);
        } else {
            couple(selected);
        }
        return;
    }
    Object* motor = watch ? engineFor(selected) : engineFor(aim);
    if (!motor) {
        motor = engineFor(selected);
    }
    if (motor && key == "m" && cargoTruck(motor->key)) {
        startDriving(motor->id);
        return;
    }
    if (motor && motor->onFloor()) {
        if (key == "t") {
            notice("M  drive     /     Automatic travel needs a track");
        }
        return;
    }
    const bool wheelSpeed = (watch || (aim && engineFor(aim))) && (key == "wheelup" || key == "wheeldown");
    if (!motor || (!wheelSpeed && key != "t" && key != "x" && key != "plus" && key != "minus" && key != "v")) {
        return;
    }
    selected = motor->id;
    if (key == "t") {
        operate(selected);
    }
    if (key == "x") {
        motor->speed *= -1;
        motor->speedBias = 0;
        ++edits;
        notice(motor->speed < 0 ? "Reverse" : "Forward");
    }
    if (wheelSpeed || key == "plus" || key == "minus") {
        const bool faster = key == "plus" || key == "wheelup";
        const double throttle = std::clamp(std::abs(motor->speed) + (faster ? 5 : -5), 2., 90.);
        // Changing cruise speed while freewheeling leaves the train's momentum intact.
        const double bias =
            motor->speedBias > .01 ? std::max(0., std::abs(motor->travelSpeed()) - throttle) : motor->speedBias;
        motor->speed = std::copysign(throttle, motor->speed);
        motor->setSpeedBias(bias);
        ++edits;
    }
    if (key == "v") {
        watch = (watch + 1) % 3;
    }
}

} // namespace play
