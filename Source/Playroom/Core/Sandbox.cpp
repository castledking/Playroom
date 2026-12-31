#include "Sandbox.h"

namespace play {
namespace {
void vehiclePose(Object& o, double& pitch, const Graph& graph) {
    const auto s = graph.sample(o.at);
    o.pose = {s.pos + Vec3{0, 0, railTop}, deg(std::atan2(s.tangent.y, s.tangent.x))};
    pitch = deg(std::asin(std::clamp(s.tangent.z, -1., 1.)));
}

constexpr double gravity = 180.; // effective cm/s² through the toy drivetrain

void accelerate(Object& motor, double slope, double seconds) {
    const double grade = motor.speed < 0 ? -slope : slope;
    if (grade < 0) {
        // Let even the slowest motor freewheel. Resistance builds with
        // actual speed so long descents ease toward the same top speed.
        constexpr double terminalSpeed = 110.; // cm/s
        const double ratio = motor.travelSpeed() / terminalSpeed;
        motor.setSpeedBias(motor.speedBias - gravity * grade * (1. - ratio * ratio) * seconds);
        return;
    }
    if (grade > 0 && motor.speedBias > 0) {
        // Spend downhill momentum on the next climb before the motor takes over.
        motor.setSpeedBias(std::max(0., motor.speedBias - gravity * grade * seconds));
        return;
    }
    constexpr double recovery = 1.35; // seconds
    const double decay = std::exp(-seconds / recovery);
    if (motor.speedBias > 0) {
        // Rolling resistance on the flat. Extra drag at high speed keeps
        // the run-out from a tall drop within a playroom-sized layout.
        constexpr double dragSpeed = 65.; // cm/s of excess speed
        motor.setSpeedBias(motor.speedBias * decay / (1. + motor.speedBias * (1. - decay) / dragSpeed));
    } else {
        // Under power the motor compensates for part of the uphill load.
        constexpr double climbLoad = 126.; // cm/s²
        const double target = -climbLoad * recovery * grade;
        motor.setSpeedBias(target + (motor.speedBias - target) * decay);
    }
}

double turnLean(Vec3 from, Vec3 to, double speed, double seconds) {
    // The change of horizontal tangent gives lateral acceleration on the
    // actual route through a switch. It also handles reversing and yaw wrap.
    const double t = std::clamp((std::abs(speed) - 27.) / 18., 0., 1.);
    if (t == 0) {
        return 0;
    }
    const double lateral = speed * (from.x * to.y - from.y * to.x) / seconds;
    // The sprung body leans outward, opposite the acceleration into the bend.
    const double angle = -deg(std::atan(lateral / 840.));
    return t * t * (3. - 2. * t) * std::clamp(angle, -3.5, 3.5);
}
} // namespace

Sandbox::Sandbox(Room initial) : room(std::move(initial)), feet(room.spawn), openLimit(room.openYaw) {
    view = {feet + Vec3{0, 0, 159}, room.spawnYaw, -10};
    auto add = [this](Item item) {
        if (builtInVehicle(item.key)) {
            item.shapes = scaleHeight(std::move(item.shapes), metric::vehicleScale);
        }
        Vec3 low{1e6, 1e6, 1e6}, high{-1e6, -1e6, -1e6};
        for (const auto& s : item.shapes) {
            const double r = s.size.length() * .5;
            low = {std::min(low.x, s.center.x - r), std::min(low.y, s.center.y - r),
                   std::min(low.z, s.center.z - r)};
            high = {std::max(high.x, s.center.x + r), std::max(high.y, s.center.y + r),
                    std::max(high.z, s.center.z + r)};
        }
        bounds[item.key] = {(low + high) * .5, high - low};
        catalogue.emplace(item.key, std::move(item));
    };
    for (auto& item : room.items) {
        add(std::move(item));
    }
    for (const auto& seed : room.objects) {
        if (!catalogue.count(seed.key) || catalogue.at(seed.key).role != VehicleRole::None) {
            continue;
        }
        Id id = state.next++;
        state.objects.emplace(id, Object{id, seed.key, seed.pose});
    }
    const std::map<std::string, std::string> labels{
        {"curve", "Curve  /  45 degrees, R40"},
        {"curve.tight.90", "Tight curve  /  90 degrees, R20"},
        {"curve.90", "Quarter curve  /  90 degrees, R40"},
        {"curve.long.45", "Long curve  /  45 degrees, R60"},
        {"curve.long.90", "Long curve  /  90 degrees, R60"},
        {"fork.left", "Small left fork  /  90 degree switch"},
        {"fork.right", "Small right fork  /  90 degree switch"},
        {"fork.t", "T junction  /  90 degree fork"},
        {"fork.y", "Y switch  /  Left or right fork"},
        {"fork.three", "3-way fork switch  /  Straight, left or right"},
        {"parallel.left", "Parallel fork  /  Left switch"},
        {"parallel.right", "Parallel fork  /  Right switch"},
        {"bridge.rainbow", "Rainbow bridge  /  Train lights"},
        {"left", "Left switch"},
        {"right", "Right switch"},
        {"incline", "Incline"},
        {"stop", "End stop"},
        {"crossing", "Crossing  /  40 cm"},
        {"crossing.compact", "Compact crossing  /  20 cm"},
        {"bridge", "Bridge"},
        {"station", "Station"},
        {"grand.station", "Grand Central Station"},
        {"grand.hall", "Grand Central Station  /  Open base"},
        {"city", "City Center  /  Yellow tower crossing"},
        {"tower", "Clock tower  /  Three-level bell tower"},
        {"bridge.red", "Red suspension bridge"},
        {"bridge.blue", "Blue suspension bridge"},
        {"incline.left", "Incline  /  Curved left"},
        {"incline.right", "Incline  /  Curved right"},
        {"hill.straight", "Tunnel hill  /  Straight"},
        {"hill.curve", "Tunnel hill  /  Curved"},
        {"incline.mountain", "Mountain incline"},
        {"mountain", "Mountain"},
        {"metric.curve", "Standard curve  /  90 degrees R15.24"},
        {"metric.jumbo", "Jumbo curve  /  90 degrees R22.86"},
        {"metric.incline", "Straight incline  /  38.1 cm run, 10.2 cm rise"},
        {"metric.left", "Curved incline left  /  10.2 cm rise"},
        {"metric.right", "Curved incline right  /  10.2 cm rise"},
        {"alpine.hill", "Mountain tunnel hill  /  Arch"},
        {"ramp.floor", "Floor ramp  /  Ground entry and exit"},
        {"alpine.end", "Mountain curl  /  Switchable ramp"},
        {"alpine.curl", "Mountain curl  /  Open connector"},
        {"alpine.ridge", "Mountain ramp  /  Hill arch to summit"},
        {"alpine.summit", "Legacy mountain ramp  /  Edge joint"},
        {"alpine.approach", "Legacy lower ramp  /  Hill arch to lodge"},
        {"alpine.extension", "Legacy upper ramp  /  Lodge to summit"},
        {"alpine.ramp", "Legacy direct ramp  /  20.4 cm climb"},
        {"mountain.ramp", "Legacy direct ramp  /  36 cm climb"},
        {"mountain.buffer", "Mountain end stop  /  Green"},
        {"mountain.stop", "Legacy mountain end stop  /  Green"}};
    for (const auto& [key, def] : rails()) {
        const bool structure = isBridge(key) || key == "station" || isIncline(key) || tunnelHill(key) ||
                               floorStructure(key) || key == "mountain" || mountainStop(key) || cityLandmark(key);
        const auto family = railFamily(key);
        const auto profile = railProfile(key);
        std::string label = labels.count(profile) ? labels.at(profile)
                           : (room.railLabels.count(key) ? room.railLabels.at(key) : key);
        if (const auto* size = straightSize(profile)) {
            label = size->name;
        } else if (key.starts_with("metric.") && !labels.count(key) && labels.count(mouldKey(key))) {
            label = labels.at(mouldKey(key)) + "  /  10.2 cm";
        }
        if (profile != family) {
            label = "Gray " + label;
        } else if (family != key) {
            label = "Legacy R38  /  " + (family == "curve" ? std::string("Curve  /  45 degrees") : label);
        }
        add({key, label, structure ? "structures" : "track", trackShapes(key, 0)});
        if (isBridge(key)) {
            auto& models = bridgeModels[key];
            for (unsigned mask = 0; mask < models.size(); ++mask) {
                models[mask] = trackShapes(key, 0, true, mask);
            }
        } else if (def.switchPort >= 0) {
            // State zero on the floor uses the catalogue model.
            auto& variants = branches[key];
            const int count = switchSettings(key);
            for (int i = 1; i < 2 * count; ++i) {
                variants.push_back(trackShapes(key, i / 2, i % 2));
            }
        } else if (hasRaisedVariant(key) || profile == "crossing" || profile == "crossing.compact" ||
                   profile == "stop") {
            guarded[key] = trackShapes(key, 0, true);
        }
    }
    // Scenery has no rail paths. A rail resting on the shelf remains its own editable object.
    const auto mountain = mountainShapes();
    const auto loaded = withCargo(mountain, {20.5, -8.5, 1.});
    add({"mountain.peak", "Mountain base  /  Classic chalet", "structures", mountain});
    add({"mountain.loaded", "Mountain base  /  Cargo ready", "structures", loaded});
    // The same model uses a different rail attachment point in older rooms.
    add({"mountain.base", "Mountain base  /  Edge joint", "structures", mountain});
    add({"mountain.tray", "Mountain base  /  Cargo ready", "structures", loaded});
    // Existing rooms can still contain the retired lower lodge and its cargo.
    auto lodge = scaleHeight(alpineLodgeShapes(), metric::verticalScale);
    add({"alpine.lodge", "Mountain lodge  /  Cargo chute", "structures", lodge});
    add({"alpine.tray", "Mountain lodge  /  Cargo ready", "structures",
         withCargo(std::move(lodge), {20.5, -8.5, metric::verticalScale})});
    add({"support", "Elevated support", "structures", supportShapes()});
    add({"strut", "Strut  /  Two legs, 12 cm", "structures", strutShapes()});
    add({"metric.plinth", "Mountain platform  /  5.4 cm elevated support base", "structures",
         mountainPlatform(false)});
    add({"metric.plinth.gray", "Gray mountain platform  /  5.4 cm strut base", "structures",
         mountainPlatform(true)});
    add({"metric.strut", "Strut  /  Two legs, 10.2 cm", "structures",
         scaleHeight(strutShapes(), metric::verticalScale)});
    add({"metric.support", "Elevated support  /  10.2 cm", "structures",
         scaleHeight(supportShapes(), metric::verticalScale)});
    add({"alpine.truck", "Mountain cargo truck", "trains", withCargo(alpineCarShapes(), {-3.5, 0, 4}),
         VehicleRole::Engine});
    add({"alpine.empty", "Mountain cargo truck  /  Empty", "trains", alpineCarShapes(), VehicleRole::Engine});
    add({"alpine.crate", "Mountain cargo crate", "structures",
         scaleHeight(alpineCrateShapes(), metric::vehicleScale)});
    add({"engine", "Motor locomotive", "trains", vehicleShapes(true), VehicleRole::Engine});
    add({"car", "Passenger carriage", "trains", vehicleShapes(false), VehicleRole::Carriage});
    add({"express", "Express locomotive", "trains", expressShapes(true), VehicleRole::Engine});
    add({"coach", "Express passenger coach", "trains", expressShapes(false), VehicleRole::Carriage});
    add({"silver.engine", "Silver streamliner", "trains", silverShapes(true), VehicleRole::Engine});
    add({"silver.coach", "Silver passenger coach", "trains", silverShapes(false), VehicleRole::Carriage});
    notice("Welcome home     /     Find the low door on the right     /     H  controls");
}

Object* Sandbox::active(Id id) {
    return state.get(id) ? &state.objects.at(id) : nullptr;
}

// Preserve the shortcuts of a classic railway, including old ledge layouts.
bool Sandbox::classicHeights() const {
    for (const auto& [id, o] : state.objects) {
        if (!o.stored && levelHeight(o.key) == railRise &&
            (o.strut() || isBridge(o.key) || isIncline(o.key) || tunnelHill(o.key) || isTower(o.key) ||
             grandStation(o.key) || o.key == "mountain" || classicMountain(o.key) ||
             (o.rail() && o.pose.pos.z > .001 && std::abs(std::remainder(o.pose.pos.z, railRise)) < .001))) {
            return true;
        }
    }
    return false;
}

const Shapes& Sandbox::shapes(const Object& o) const {
    if (cargoSource && o.id == cargoSource && carriesCrate(o.key)) {
        return catalogue.at(cargoState(o.key, false)).shapes;
    }
    if (o.pose.pos.z >= (isBridge(o.key) ? levelHeight(o.key) : metric::rise) - .001) {
        if (isBridge(o.key)) {
            // Older layouts can already have a loose strut at a bearing.
            // Keep it selectable and show the integral legs only where needed.
            unsigned mask = 0;
            const auto bearings = bridgeBearings(o.key, rails().at(o.key).paths.front().length);
            for (unsigned i = 0; i < bearings.size(); ++i) {
                const Vec3 foot = o.pose.world({bearings[i], 0, -levelHeight(o.key)});
                if (const auto it = obstructedPiers.find(o.id);
                    it != obstructedPiers.end() && (it->second & (1u << i))) {
                    continue;
                }
                if (std::none_of(struts.begin(), struts.end(), [&](Pose p) {
                        return std::abs(p.pos.z - foot.z) < .001 &&
                               std::hypot(p.pos.x - foot.x, p.pos.y - foot.y) < 3.5;
                    })) {
                    mask |= 1u << i;
                }
            }
            return bridgeModels.at(o.key)[mask];
        }
        if (const auto it = guarded.find(o.key); it != guarded.end()) {
            return it->second;
        }
    }
    const int variant = 2 * o.branch + (o.pose.pos.z >= metric::rise - .001);
    if (variant && branches.count(o.key)) {
        return branches.at(o.key).at(variant - 1);
    }
    return catalogue.at(o.key).shapes;
}
bool Sandbox::greenRamp(const Object& ramp) const {
    if (ramp.key != "ramp.floor") {
        return false;
    }
    // Test the actual socket, including the placement ghost. This keeps the
    // finish reversible after moving, storing or undoing either piece.
    for (const auto& [id, other] : state.objects) {
        if (other.stored || lifted(id) || !isIncline(other.key)) {
            continue;
        }
        const auto& foot = rails().at(other.key).ports.front();
        if (foot.type == "standard" && (other.pose.world(foot.pos) - ramp.pose.pos).length() <= .001 &&
            std::abs(std::remainder(other.pose.yaw + foot.yaw - ramp.pose.yaw, 360.)) <= .001) {
            return true;
        }
    }
    return false;
}

Part Sandbox::part(const Object& o) const {
    Part result{o.id, o.pose, &shapes(o)};
    if (o.rail()) {
        result.rail = &rails().at(o.key);
        result.greenRamp = greenRamp(o);
        result.branch = o.branch;
    }
    result.model = o.branch ? o.key + ".branch" : o.key;
    if (o.branch > 1) {
        result.model += std::to_string(o.branch);
    }
    if (o.vehicle()) {
        Object copy = o;
        if (!o.onFloor()) {
            vehiclePose(copy, result.pitch, graph);
        }
        result.pose = copy.pose;
        result.roll = o.roll;
        result.moving = true;
    }
    return result;
}
void Sandbox::notice(const std::string& message) {
    toast = message;
    toastTime = 3.2;
}
void Sandbox::checkpoint() {
    ++edits;
    if (history.size() >= 64) {
        history.pop_front();
    }
    history.push_back(state);
    future.clear();
}
void Sandbox::clearHand() {
    const bool returning = ghost.object.id != 0 || !moveSource.empty();
    if (!moveSource.empty()) {
        moveSource.clear();
        remaining = {};
        refreshStruts();
    }
    cargoSource = cargoDestination = 0;
    anchorPorts.clear();
    flipped = false;
    ghost = {};
    heldStrut.clear();
    paste.clear();
    reach = raise = spin = 0;
    nudge = {};
    magnet = true;
    ++revision;
    if (returning && !canStand(feet, crouched ? 108 : 174, doorYaw)) {
        feet = room.spawn;
        if (!fly) {
            view.pos = feet + Vec3{0, 0, crouched ? 94. : 159.};
        }
    }
}
void Sandbox::refreshStruts(Id newTrack) {
    struts.clear();
    obstructedPiers.clear();
    for (auto& [id, o] : state.objects) {
        // An upper bridge may predate a new fork below it. Clear any bearing
        // whose integral feet would stand in a lower train's path. Recheck
        // on layout changes, never per frame or per moving vehicle.
        if (isBridge(o.key) && !o.stored && !lifted(id) && o.pose.pos.z >= levelHeight(o.key) - .001) {
            const auto bearings = bridgeBearings(o.key, longRun);
            for (unsigned i = 0; i < bearings.size(); ++i) {
                for (double y : {-columnOffset, columnOffset}) {
                    const auto foot = o.pose.world({bearings[i], y, -levelHeight(o.key)});
                    if (placementGraph().nearest(foot, railWidth / 2 + 1.8)) {
                        obstructedPiers[id] |= 1u << i;
                        break;
                    }
                }
            }
        }
        if (!o.stored && o.strut() && !lifted(id)) {
            // A lower line added after its supports turns their openings
            // in the same edit. Loading and undo preserve the original poses.
            if (newTrack) {
                faceUnderpass(o.pose, newTrack);
            }
            struts.push_back(o.pose);
        }
    }
}
void Sandbox::rebuild(Id newTrack) {
    graph = state.network();
    refreshStruts(newTrack);
    // Keep the previous stop when an existing layout uses the space
    // where the open leaf would now fold back against the wall.
    constexpr double oldStop = 114;
    openLimit = room.openYaw;
    const Pose door{room.hinge, room.openYaw};
    if (openLimit > oldStop && !room.door.empty()) {
        const auto& leaf = room.door.front();
        for (const auto& [id, o] : state.objects) {
            if (o.stored || o.vehicle()) {
                continue;
            }
            const auto& box = bounds.at(o.key);
            if ((o.pose.world(box.center) - door.world(leaf.center)).length() <=
                    (box.size.length() + leaf.size.length()) * .5 &&
                overlapsSolid(o.pose, shapes(o), door, room.door)) {
                openLimit = oldStop;
                break;
            }
        }
    }
    ++revision;
    if (!state.get(selected)) {
        selected = 0;
        watch = 0;
    }
    if (const auto* track = state.get(lastTrack); !track || (!track->rail() && !mountainBase(track->key))) {
        lastTrack = 0;
    } else if (!track->rail() || buildPath >= int(rails().at(track->key).paths.size())) {
        buildPath = 0;
    }
    if (holding()) {
        project();
    }
}
void Sandbox::undo(bool redo) {
    auto& src = redo ? future : history;
    auto& dst = redo ? history : future;
    if (src.empty()) {
        notice(redo ? "Nothing to redo" : "Nothing to undo");
        return;
    }
    clearHand();
    clearMarks();
    dst.push_back(std::move(state));
    state = std::move(src.back());
    ++edits;
    src.pop_back();
    rebuild();
    if (!canStand(feet, crouched ? 108 : 174, doorYaw)) {
        feet = room.spawn;
        view.pos = feet + Vec3{0, 0, 159};
    }
    notice(redo ? "Change restored" : "Change undone");
}
bool Sandbox::load(const std::vector<uint8_t>& bytes) {
    auto loaded = decodeLayout(bytes, catalogue);
    if (!loaded) {
        notice("Cannot read this layout");
        return false;
    }
    // Check the complete candidate before changing the live graph, selection or
    // undo history. Rail-bound vehicles have already been checked by the decoder.
    loaded->splitGrandStations();
    const Id firstNew = loaded->next;
    const auto moved = loaded->adaptToRoom(room);
    const bool raised = raiseLedgeItems(*loaded);
    const Pose door{room.hinge, loaded->open ? room.openYaw : 0};
    const bool movedDoor =
        std::any_of(moved.begin(), moved.end(), [&](Id id) { return loaded->objects.at(id).bin(); });
    // The bridge envelope must be independent of any loose trestles in the outgoing session.
    auto envelope = [&](const Object& o) -> const Shapes& {
        return isBridge(o.key) && o.pose.pos.z >= levelHeight(o.key) - .001 ? bridgeModels.at(o.key)[3]
                                                                            : shapes(o);
    };
    // Older desks included a lamp in their mesh. Even a stored lamp has a
    // record after conversion, so only split the old desks once, after any
    // room migration has moved them into their final positions.
    if (catalogue.contains("desk.lamp") &&
        std::none_of(loaded->objects.begin(), loaded->objects.end(),
                     [](const auto& pair) { return pair.second.key == "desk.lamp"; })) {
        for (const auto& [id, desk] : loaded->objects) {
            if (id >= firstNew || loaded->next > 8192) {
                break;
            }
            if (desk.key == "desk") {
                const Id lamp = loaded->next++;
                const Pose pose{desk.pose.world(Room::deskLamp), desk.pose.yaw};
                loaded->objects.emplace(lamp, Object{lamp, "desk.lamp", pose, 0, desk.stored});
            }
        }
    }
    // New furnishings are optional. Keep them in storage if their proposed
    // position has already been occupied in the saved room.
    for (Id id = firstNew; id < loaded->next; ++id) {
        auto& furnishing = loaded->objects.at(id);
        furnishing.stored =
            furnishing.stored || !fitsRoom(furnishing) ||
            std::any_of(loaded->objects.begin(), loaded->objects.end(), [&](const auto& pair) {
                const auto& item = pair.second;
                return item.id != id && !item.stored && !item.vehicle() &&
                       overlapsSolid(item.pose, envelope(item), furnishing.pose, shapes(furnishing));
            });
    }
    for (const auto& [id, o] : loaded->objects) {
        if (o.stored || (o.vehicle() && !o.onFloor())) {
            continue;
        }
        if (!fitsRoom(o)) {
            notice("Layout unchanged   /   " + catalogue.at(o.key).label + " does not fit this room");
            return false;
        }
        if (moved.empty()) {
            continue;
        }
        const auto& model = envelope(o);
        if (movedDoor && overlapsSolid(o.pose, model, door, room.door)) {
            notice("Layout unchanged   /   Blocked cupboard door");
            return false;
        }
        // Only new furniture placements need item-vs-item checks. Replaying
        // normal placement on every rail could disturb existing junctions.
        for (Id other : moved) {
            const auto& item = loaded->objects.at(other);
            if (other != id && overlapsSolid(o.pose, model, item.pose, shapes(item))) {
                notice("Layout unchanged   /   Blocked space for " + catalogue.at(item.key).label);
                return false;
            }
        }
    }
    state = std::move(*loaded);
    panel = Panel::None;
    watch = selected = lastTrack = 0;
    clearMarks();
    clearHand();
    history.clear();
    future.clear();
    rebuild();
    doorYaw = state.open ? openLimit : 0;
    fly = crouched = false;
    walkView.reset();
    feet = room.spawn;
    view = {feet + Vec3{0, 0, 159}, room.spawnYaw, -10};
    notice(moved.empty() && state.next == firstNew && !raised ? "Layout restored"
                                                              : "Layout restored   /   Room furnishings updated");
    return true;
}

bool Sandbox::occupied(Id id) const {
    for (const auto& [other, o] : state.objects) {
        if (!o.stored && o.vehicle() && o.at.id == id) {
            return true;
        }
    }
    return false;
}

bool Sandbox::store(Id id) {
    return storeMany({id});
}

bool Sandbox::storeMany(const std::set<Id>& ids) {
    if (ids.empty() || std::any_of(ids.begin(), ids.end(), [&](Id id) { return !state.get(id); })) {
        return false;
    }
    for (const auto& [id, o] : state.objects) {
        if (!o.stored && o.vehicle() && ids.contains(o.at.id) && !ids.contains(id)) {
            notice("Move the train off this track first");
            return false;
        }
    }
    // Remove all bases before settling anything left on top of them.
    checkpoint();
    for (Id id : ids) {
        Object& o = state.objects.at(id);
        o.running = false;
        o.speedBias = o.roll = 0;
        o.stored = true;
        if (fittedStation(o.key)) {
            o.key = stationHall(o.key);
        }
        o.parent = 0;
    }
    for (Id id : ids) {
        const auto& o = state.objects.at(id);
        if (!o.vehicle() && !o.rail()) {
            settleAbove(o);
        }
    }
    separateVehicles(ids);
    clearMarks();
    clearHand();
    rebuild();
    notice("Returned to storage     /     L  restore items");
    return true;
}

Object* Sandbox::engineFor(Id id) {
    Object* o = active(id);
    while (o && o->parent) {
        o = active(o->parent);
    }
    return o && o->motor() ? o : nullptr;
}

// Only split links on a committed move. Cancelling a pickup leaves both
// the original couplings and the train's running state untouched.
void Sandbox::separateVehicles(const std::set<Id>& moved) {
    for (auto& [id, car] : state.objects) {
        if (car.parent && moved.contains(id) != moved.contains(car.parent)) {
            car.parent = 0;
        }
    }
    // As with K, a detached tail becomes loose cars. Saved coupling
    // chains must always lead to a locomotive.
    for (auto& [id, car] : state.objects) {
        if (car.parent && !engineFor(id)) {
            car.parent = 0;
        }
    }
}

bool Sandbox::togglePoints(Id id, int entry) {
    Object* o = active(id);
    if (!o || !branches.count(o->key) || entry < 0 || entry > (isTee(o->key) ? 2 : 0)) {
        return false;
    }
    const int next = isTee(o->key) ? o->branch ^ (1 << entry) : (o->branch + 1) % switchSettings(o->key);
    return setPoints(*o, next, entry);
}

bool Sandbox::setPoints(Object& piece, int branch, int entry) {
    if (occupied(piece.id)) {
        notice("Wait for the train to clear the switch");
        return false;
    }
    selected = piece.id;
    checkpoint();
    piece.branch = branch;
    rebuild();
    const bool alternate = (branch & (1 << entry)) != 0;
    if (isThreeWay(piece.key)) {
        notice(std::string("3-way fork  /  ") + forkRoutes[branch]);
    } else if (entry) {
        notice(std::string(entry == 1 ? "Left arm" : "Right arm") + (alternate ? " to stem" : " straight across"));
    } else if (isTee(piece.key) || railProfile(piece.key) == "fork.y") {
        notice(alternate ? "Points set right" : "Points set left");
    } else {
        notice(alternate ? "Points set to branch" : "Points set straight");
    }
    return true;
}

bool Sandbox::operate(Id id) {
    if (id == -1) {
        checkpoint();
        state.open = !state.open;
        notice(state.open ? "C  crouch to enter the toy cupboard" : "Closing the cupboard");
        return true;
    }
    Object* o = active(id);
    if (!o) {
        return false;
    }
    selected = id;
    if (o->bin()) {
        menu(Panel::Catalogue, o->key == "bin.misc" ? "" : o->key.substr(4));
        return true;
    }
    if (mountainBase(o->key) && carriesCrate(o->key)) {
        return takeCargo(id);
    }
    if (alpineCurl(o->key)) {
        const bool closing = o->key == "alpine.curl";
        if (closing && (linked(id, 0) || occupied(id))) {
            notice("Clear the curl and disconnect the lower track first");
            return false;
        }
        checkpoint();
        o->key = closing ? "alpine.end" : "alpine.curl";
        lastTrack = id;
        rebuild();
        notice(closing ? "End stop closed" : "Lower connector open");
        return true;
    }
    if (branches.count(o->key)) {
        return togglePoints(id, 0);
    }
    if (o->carriage()) {
        return couple(id);
    }
    if (o->onFloor()) {
        return startDriving(id);
    }
    if (auto* engine = engineFor(id)) {
        engine->running = !engine->running;
        engine->speedBias = 0;
        ++edits;
        selected = engine->id;
        notice(engine->running ? "Motor on     /     X  reverse     V  camera" : "Motor stopped");
        return true;
    }
    return retrieve(o->key, id);
}

bool Sandbox::couple(Id id) {
    Object* picked = active(id);
    if (!picked || !picked->vehicle() || picked->onFloor()) {
        return false;
    }
    std::map<Id, Id> next;
    for (const auto& [k, o] : state.objects) {
        if (o.parent) {
            next[o.parent] = k;
        }
    }
    auto detach = [&](Id first) {
        checkpoint();
        for (Id i = first; i; i = next[i]) {
            state.objects.at(i).parent = 0;
        }
        notice("Carriage released");
        return true;
    };
    if (picked->parent) {
        return detach(id);
    }
    double best = 46;
    Id match = 0, tail = 0;
    Cursor seat{};
    for (const auto& [k, motor] : state.objects) {
        if (motor.stored || !motor.motor() || motor.onFloor() || (picked->motor() && k != id)) {
            continue;
        }
        Id end = k;
        while (next[end]) {
            end = next[end];
        }
        Cursor behind = state.objects.at(end).at;
        if (!graph.advance(behind, -couplingDistance)) {
            continue;
        }
        const Sample target = graph.sample(behind);
        bool clear = true;
        for (const auto& [vid, v] : state.objects) {
            if (v.stored || !v.motor()) {
                continue;
            }
            if (trainConflict(v.vehicleSample(graph), target, 14)) {
                clear = false;
            }
        }
        if (!clear) {
            continue;
        }
        for (const auto& [cid, car] : state.objects) {
            if (car.stored || !car.carriage() || car.parent || (!picked->motor() && cid != id)) {
                continue;
            }
            const Vec3 pos = graph.sample(car.at).pos;
            const double gap = (pos - target.pos).length();
            if (sameTrainLevel(pos, target.pos) && gap < best) {
                best = gap;
                match = cid;
                tail = end;
                seat = behind;
            }
        }
    }
    if (!match && picked->motor() && next[id]) {
        Id end = id;
        while (next[end]) {
            end = next[end];
        }
        return detach(end);
    }
    if (!match) {
        notice("Place a carriage close behind the locomotive");
        return false;
    }
    const Sample target = graph.sample(seat);
    for (const auto& [vid, v] : state.objects) {
        if (vid == match || v.stored || !v.vehicle()) {
            continue;
        }
        if (trainConflict(v.vehicleSample(graph), target, 14)) {
            notice("No room behind this train");
            return false;
        }
    }
    checkpoint();
    auto& car = state.objects.at(match);
    car.parent = tail;
    car.at = seat;
    notice("Carriage coupled");
    return true;
}

void Sandbox::animate(double seconds) {
    const double target = state.open ? openLimit : 0;
    if (doorYaw != target) {
        const double next = doorYaw + std::clamp(target - doorYaw, -seconds * 115, seconds * 115);
        if (canStand(feet, crouched ? 108 : 174, next)) {
            doorYaw = next;
        }
    }
    if (cargoSource || !moveSource.empty() || (holding() && ghost.object.id)) {
        return;
    }
    // Advance the whole consist atomically. At an open end the train stays
    // together, including when a carriage leads while backing up.
    // Each vehicle is a collision target for every other train. Sample it
    // once and update that position only when its whole train commits a move.
    std::map<Id, TrainBody> bodies;
    double fastest = 0;
    for (auto& [id, o] : state.objects) {
        if (!o.stored && o.vehicle()) {
            bodies.emplace(id, TrainBody{&o, engineFor(id), o.vehicleSample(graph)});
            fastest = std::max(fastest, std::abs(o.travelSpeed()));
        }
    }
    for (const auto& [id, body] : bodies) {
        if (body.vehicle->parent) {
            bodies.at(body.vehicle->parent).next = id;
        }
    }
    // Limit distance per step so even a fast train can stop close to a
    // buffer and guide the next car through the shortest switch in reverse.
    constexpr double maxStep = .75; // cm
    const int steps = std::max(1, int(std::ceil((fastest + gravity * seconds) * seconds / maxStep)));
    for (int i = 0; i < steps; ++i) {
        advanceTrains(seconds / steps, bodies);
    }
}

void Sandbox::advanceTrains(double seconds, std::map<Id, TrainBody>& bodies) {
    const double settle = std::exp(-seconds / .12);
    struct Move {
        TrainBody* body;
        Cursor at;
        Sample after;
        double weight;
    };
    std::vector<Move> positions;
    for (auto& [id, body] : bodies) {
        auto* car = body.vehicle;
        car->roll *= settle;
        if (std::abs(car->roll) < 1e-5) {
            car->roll = 0;
        }
    }
    for (auto& [id, head] : bodies) {
        Object& motor = *head.vehicle;
        if (!motor.running) {
            continue;
        }
        // Average the grade under the train, weighting the powered car more
        // heavily. The rear cars can still be climbing as the cab crests.
        positions.clear();
        double slope = 0, mass = 0;
        for (Id k = id; k;) {
            auto& body = bodies.at(k);
            const double weight = k == id ? 1.5 : 1.;
            slope += weight * body.sample.tangent.z;
            mass += weight;
            positions.push_back({&body, body.vehicle->at, {}, weight});
            k = body.next;
        }
        // Sample gravity on both sides of the move to follow the eased
        // grade at a crest or foot without gaining energy each lap.
        accelerate(motor, slope / mass, seconds * .5);
        const double step = motor.travelSpeed() * seconds;
        bool ok = true, blocked = false;
        for (auto& move : positions) {
            const Object& vehicle = *move.body->vehicle;
            // A reversal on the points must retrace the adjacent car's
            // occupied path even if the points face the other branch.
            const Id ahead = step > 0 ? vehicle.parent : move.body->next;
            const Cursor* guide = ahead ? &state.objects.at(ahead).at : nullptr;
            if (!graph.advance(move.at, step, guide)) {
                ok = false;
                break;
            }
            // Kinematic buffer stop. A separated train can back away immediately.
            move.after = graph.sample(move.at);
            for (const auto& [otherId, other] : bodies) {
                if (other.engine == &motor) {
                    continue;
                }
                const auto& there = other.sample;
                if (trainConflict(there, move.after) &&
                    (there.pos - move.after.pos).length() < (there.pos - move.body->sample.pos).length()) {
                    blocked = true;
                    ok = false;
                    break;
                }
            }
            if (blocked) {
                break;
            }
        }
        if (ok) {
            double endSlope = 0;
            for (const auto& move : positions) {
                move.body->vehicle->at = move.at;
                endSlope += move.weight * move.after.tangent.z;
                move.body->vehicle->roll +=
                    (1 - settle) * turnLean(move.body->sample.tangent, move.after.tangent, step / seconds, seconds);
                move.body->sample = move.after;
            }
            accelerate(motor, endSlope / mass, seconds * .5);
        } else {
            motor.running = false;
            motor.speedBias = 0;
            notice(blocked ? "Train ahead     /     Stop or reverse"
                           : "End of line     /     X  reverse     T  restart");
        }
    }
}

Camera Sandbox::camera() const {
    if (!watch || !state.get(selected)) {
        return view;
    }
    const auto& o = state.objects.at(selected);
    if (!o.vehicle()) {
        return view;
    }
    const auto p = part(o);
    if (watch == 2 || watch == driveCab) {
        // Keep the chase camera level. In the cab, follow half of the body
        // movement so the horizon banks gently on fast corners.
        return {p.pose.world({5, 0, cargoTruck(o.key) ? 7. : 10.}), p.pose.yaw, p.pitch - 8, 92, p.roll * .5};
    }
    const Vec3 at = p.pose.pos + Vec3{0, 0, 5};
    const Vec3 offset = (driving() ? Vec3{-33, 0, 23} : Vec3{-53, 17, 36}).rotated(p.pose.yaw);
    const Hit wall = trace(at, offset.unit(), selected, true);
    return {at + offset.unit() * std::clamp(wall.distance - 2., 5., offset.length()),
            p.pose.yaw - (driving() ? 0. : 17.8), driving() ? -26. : -33., 80};
}

void Sandbox::look(double yawDelta, double pitchDelta) {
    if (watch || panel != Panel::None) {
        return;
    }
    view.yaw = std::remainder(view.yaw + yawDelta, 360.);
    view.pitch = std::clamp(view.pitch + pitchDelta, -89.5, 87.);
    if (holding()) {
        project();
    }
}

void Sandbox::tick(double seconds, Motion motion) {
    seconds = std::clamp(seconds, 0., .25);
    toastTime -= seconds;
    if (panel != Panel::None) {
        return;
    }
    while (seconds > 0) {
        // Unreal supplies float frame times. Fold a rounding remainder into
        // the final step instead of simulating every train again for a nanosecond.
        constexpr double step = 1. / 60.;
        const double dt = seconds <= step + 1e-7 ? seconds : step;
        if (driving()) {
            driveTruck(dt, motion);
        } else if (!watch) {
            movePlayer(dt, motion);
        }
        animate(dt);
        seconds -= dt;
    }
    if (holding()) {
        project();
    }
}

Frame Sandbox::frame(double aspect) const {
    Frame out;
    updateFrame(out, aspect);
    return out;
}

void Sandbox::updateFrame(Frame& out, double aspect) const {
    out.camera = camera();
    out.hud.clear();
    out.controls.clear();
    // Rebuild static geometry on edits only. A big layout can have thousands
    // of supports and track pieces, but just a few dozen rolling vehicles.
    if (out.revision != revision || out.placedCount < 2 || out.parts.size() < out.placedCount ||
        out.parts.front().shapes != &room.shell) {
        out.revision = revision;
        out.parts.clear();
        out.vehicles.clear();
        out.parts.reserve(state.objects.size() + 2);
        out.parts.push_back({0, {}, &room.shell});
        out.parts.push_back({-1, {room.hinge, doorYaw}, &room.door, 0, true, true});
        for (const auto& [id, o] : state.objects) {
            if (!o.stored && id != ghost.object.id && !lifted(id)) {
                if (o.vehicle()) {
                    out.vehicles.push_back(out.parts.size());
                }
                out.parts.push_back(part(o));
            }
        }
        out.placedCount = out.parts.size();
    } else {
        out.parts.resize(out.placedCount);
        out.parts[1].pose.yaw = doorYaw;
        for (size_t index : out.vehicles) {
            auto& entry = out.parts[index];
            entry = part(state.objects.at(entry.id));
        }
    }
    // One light per occupied deck, even when both an engine and coach are on it.
    std::set<Id> litBridges;
    for (size_t index : out.vehicles) {
        const auto& o = state.objects.at(out.parts[index].id);
        const Object* track = state.get(o.at.id);
        if (track && mouldKey(track->key) == "bridge.rainbow" && track->id != ghost.object.id &&
            !lifted(track->id) && litBridges.insert(track->id).second) {
            out.parts.push_back({Part::lightOverlay, track->pose, &rainbowLights(), 0, true, true});
        }
    }
    drawGuides(out);
    auto preview = [&](const Proposal& placement) {
        const auto& o = placement.object;
        Part piece{-2, o.pose, &shapes(o), placement.pitch, ghost.valid, true};
        if (o.rail()) {
            piece.rail = &rails().at(o.key);
            piece.greenRamp = greenRamp(o);
            piece.branch = o.branch;
        }
        out.parts.push_back(piece);
    };
    if (!paste.empty()) {
        for (const auto& piece : paste) {
            preview(piece);
        }
    } else if (holding()) {
        if (ghost.platform) {
            Proposal foot;
            foot.object = {0, plinthFor(ghost.object.key), *ghost.platform};
            preview(foot);
        }
        preview(ghost);
    }
    const double ratio = std::isfinite(aspect) && aspect > 0 ? aspect : 16. / 9;
    const double scale = hudScale(ratio, 1.);
    hud(out, ratio / scale, 1. / scale);
}
} // namespace play
