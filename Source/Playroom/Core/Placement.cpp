#include "Sandbox.h"

namespace play {
namespace {
bool walkOver(const Object& o) {
    return (o.rail() && !tunnelHill(o.key) && !cityLandmark(o.key) && !floorStructure(o.key) &&
            o.key != "mountain") ||
           o.strut() || o.vehicle();
}
const Path& incomingRoute(const RailDef& def, double height) {
    if (isTower(def.key) && std::abs(height - 2 * levelHeight(def.key)) < .001) {
        return def.paths.back();
    }
    const bool stacked = tunnelHill(def.key) || mouldKey(def.key) == "grand.station";
    return stacked && height >= levelHeight(def.key) - .001 ? def.paths.back() : def.paths.front();
}
// The last pitched segment uses a conservative box extending slightly below
// the crest. Allow the strut's narrow cap to seat at that exact joint.
bool seated(const Object& strut, const Object& ramp) {
    if (!strut.strut() || !isIncline(ramp.key)) {
        return false;
    }
    const Vec3 high = ramp.pose.world(rails().at(ramp.key).ports[1].pos);
    return (high - strut.pose.world({0, 0, levelHeight(strut.key)})).length() < .001;
}

Pose attach(const Port& socket, const Port& entry) {
    const double yaw = std::remainder(socket.yaw + 180 - entry.yaw, 360.);
    return {socket.pos - entry.pos.rotated(yaw), yaw};
}

// Inverse of summitPose, used by both the placement preview and F.
Pose mountainAt(const std::string& key, Pose joint) {
    return {joint.pos - summitOffset(key).rotated(joint.yaw), joint.yaw};
}

const char* summitStop(const Object& mountain) {
    return centeredSummit(mountain.key) ? "mountain.buffer" : "mountain.stop";
}

bool fitsSummit(const RailDef& def, double height) {
    return mountainRamp(def.key) &&
           std::abs(mountainFoot(def.key) + def.ports[def.paths.front().to].pos.z - height) < .001;
}

Pose onTrestle(Pose seat, const std::string& key, double rotation) {
    seat.yaw = std::remainder(seat.yaw + rotation, 360.);
    if (isBridge(key)) {
        const double length = rails().at(key).paths.front().length;
        seat.pos = seat.world({-bridgeBearings(key, length).front(), 0, levelHeight(key)});
    }
    return seat;
}

Vec3 untilt(Vec3 p, double pitch, double roll) {
    if (pitch) {
        const double c = std::cos(rad(pitch)), t = std::sin(rad(pitch));
        p = {p.x * c + p.z * t, p.y, p.z * c - p.x * t};
    }
    if (roll) {
        const double c = std::cos(rad(roll)), t = std::sin(rad(roll));
        p = {p.x, p.y * c - p.z * t, p.z * c + p.y * t};
    }
    return p;
}
Vec3 inverseRotate(Vec3 p, const Shape& s) {
    return untilt(p.rotated(-s.yaw), s.pitch, s.roll);
}
bool rayBox(Vec3 p, Vec3 d, Vec3 size, double& t) {
    double nearT = 0, farT = t;
    auto slab = [&](double a, double b, double half) {
        if (std::abs(b) < 1e-8) {
            return std::abs(a) <= half;
        }
        double lo = (-half - a) / b, hi = (half - a) / b;
        if (lo > hi) {
            std::swap(lo, hi);
        }
        nearT = std::max(nearT, lo);
        farT = std::min(farT, hi);
        return nearT <= farT;
    };
    if (!slab(p.x, d.x, size.x * .5) || !slab(p.y, d.y, size.y * .5) || !slab(p.z, d.z, size.z * .5)) {
        return false;
    }
    t = nearT;
    return true;
}
// At a given height, the stair underside cuts a rectangle off the plan.
// Above the landing it also closes off the whole low closet, so a camera
// or a held object can't get into the void above the exposed stair treads.
double slopeLimitY(const Room& room, double z) {
    return room.shortWall() - (z - room.closetHeight) / room.slopeTangent();
}
bool clearsSlope(const Room& room, Vec3 head, double radius) {
    if (head.z <= room.closetHeight) {
        return true;
    }
    const double dx = std::max(0., head.x - room.recessDepth);
    const double dy = std::max(0., slopeLimitY(room, head.z) - head.y);
    return dx * dx + dy * dy >= radius * radius;
}
constexpr double cameraRadius = 4;
bool cameraClear(Vec3 p, const Shapes& blocks) {
    for (const auto& s : blocks) {
        if (!s.solid) {
            continue;
        }
        const Vec3 v = inverseRotate(p - s.center, s);
        if (std::abs(v.x) < s.size.x * .5 + cameraRadius && std::abs(v.y) < s.size.y * .5 + cameraRadius &&
            std::abs(v.z) < s.size.z * .5 + cameraRadius) {
            return false;
        }
    }
    return true;
}
constexpr double playerRadius = 21;
bool touchesPlayer(Vec3 base, double height, const Shape& s) {
    if (!s.solid || s.center.z + s.size.z * .5 <= base.z + .01 || s.center.z - s.size.z * .5 >= base.z + height) {
        return false;
    }
    Vec3 rel = (base - s.center).rotated(-s.yaw);
    const double x = std::max(std::abs(rel.x) - s.size.x * .5, 0.);
    const double y = std::max(std::abs(rel.y) - s.size.y * .5, 0.);
    return x * x + y * y < playerRadius * playerRadius;
}
struct Box {
    Vec3 c, h, x, y;
    Box(Pose pose, const Shape& shape)
        : c(pose.world(shape.center)), h(shape.size * .5), x(Vec3{1, 0, 0}.rotated(pose.yaw + shape.yaw)),
          y{-x.y, x.x, 0} {
        if (shape.roll) {
            const double a = std::abs(std::cos(rad(shape.roll))), b = std::abs(std::sin(rad(shape.roll)));
            h = {h.x, h.y * a + h.z * b, h.y * b + h.z * a};
        }
        if (shape.pitch) {
            const double a = std::abs(std::cos(rad(shape.pitch))), b = std::abs(std::sin(rad(shape.pitch)));
            h = {h.x * a + h.z * b, h.y, h.x * b + h.z * a};
        }
    }
    double extent(Vec3 axis) const { return h.x * std::abs(x.dot(axis)) + h.y * std::abs(y.dot(axis)); }
    bool overlapsXY(const Box& other) const {
        Vec3 delta = c - other.c;
        for (auto axis : {x, y, other.x, other.y}) {
            if (std::abs(delta.dot(axis)) >= extent(axis) + other.extent(axis) - .1) {
                return false;
            }
        }
        return true;
    }
    bool overlaps(const Box& other) const {
        return std::abs(c.z - other.c.z) < h.z + other.h.z - .1 && overlapsXY(other);
    }
    bool hitsSolid(Pose pose, const Shapes& parts) const {
        for (const auto& s : parts) {
            if (s.solid && overlaps(Box(pose, s))) {
                return true;
            }
        }
        return false;
    }
    bool withinPlan(const Room& room) const {
        const double dx = extent({1, 0, 0}), dy = extent({0, 1, 0});
        const double top = c.z + h.z;
        if (c.x - dx < room.stairOutsideX() - .01 || c.y - dy < -.01 || c.x + dx > room.depth + .01 ||
            c.y + dy > room.width + .01 || top > room.height + .01) {
            return false;
        }
        if (c.x - dx >= room.recessDepth) {
            return true;
        }
        // Test the rotated footprint, including pieces that straddle the
        // inside corner. Its furthest X and Y needn't be on the same edge.
        auto blocked = [&](double left, double right, double fromY, double toY) {
            if (c.y + dy <= fromY || c.y - dy >= toY || fromY >= toY || left >= right) {
                return false;
            }
            const Vec3 centre{(left + right) * .5, (fromY + toY) * .5, 0};
            return overlapsXY(Box({}, {centre, {right - left, toY - fromY, 0}, 0}));
        };
        // The only playable space beyond the entrance wall is *below* the
        // landing and its descending treads. A height nudge cannot skip
        // through a thin stair deck into the hall on the other side.
        if (c.x - dx < 0) {
            const double steps = std::clamp(std::floor((room.closetHeight - top + .01) / room.stairRise()), 0.,
                                            double(room.risers - 2));
            if (top > room.closetHeight + .01 ||
                blocked(room.stairOutsideX(), 0, 0, room.shortWall() - steps * room.stairRun())) {
                return false;
            }
        }
        if (top > room.closetHeight && blocked(0, room.recessDepth, slopeLimitY(room, top), room.width)) {
            return false;
        }
        return !blocked(room.closetX() + room.closetWidth / 2, room.recessDepth, room.shortWall(), room.width) &&
               !blocked(room.stairOutsideX(), room.recessDepth, room.shortWall() + room.closetDepth, room.width);
    }
};
} // namespace

bool overlapsSolid(Pose a, const Shapes& first, Pose b, const Shapes& second) {
    for (const auto& block : first) {
        if (block.solid && Box(a, block).hitsSolid(b, second)) {
            return true;
        }
    }
    return false;
}

Hit Sandbox::trace(Vec3 start, Vec3 direction, Id skip, bool surface, bool ignoreStruts) const {
    Hit best;
    auto test = [&](Id id, Pose pose, const auto& geometry, const Bounds* limit = nullptr,
                    double pitch = 0, double roll = 0) {
        const Vec3 p = untilt(pose.local(start), pitch, 0);
        const Vec3 d = untilt(direction.rotated(-pose.yaw), pitch, 0);
        double dist = best.distance;
        if (limit && !roll && !rayBox(p - limit->center, d, limit->size, dist)) {
            return;
        }
        const Vec3 tiltedP = untilt(p, 0, roll);
        const Vec3 tiltedD = untilt(d, 0, roll);
        for (const auto& s : geometry()) {
            if (!s.solid && !s.traceOnly && (id == 0 || surface)) {
                continue;
            }
            if (rayBox(inverseRotate((s.chassis ? p : tiltedP) - s.center, s),
                       inverseRotate(s.chassis ? d : tiltedD, s), s.size, best.distance)) {
                best.id = id;
                best.pos = start + direction * best.distance;
                best.top = pose.pos.z + s.center.z + s.size.z * .5;
                best.shelf = s.shelf && direction.z < 0 && std::abs(best.pos.z - best.top) < .01;
            }
        }
    };
    test(0, {}, [&]() -> const Shapes& { return room.shell; });
    test(-1, {room.hinge, doorYaw}, [&]() -> const Shapes& { return room.door; });
    for (const auto& [id, o] : state.objects) {
        if (o.stored || id == skip || lifted(id) || (surface && (o.rail() || o.vehicle())) || (ignoreStruts && o.strut())) {
            continue;
        }
        const auto model = o.vehicle() ? part(o) : Part{id, o.pose};
        test(id, model.pose, [&]() -> const Shapes& { return shapes(o); }, &bounds.at(o.key), model.pitch, model.roll);
    }
    return best;
}

Hit Sandbox::focus() const {
    const Camera eye = camera();
    Hit hit = trace(eye.pos, eye.forward(), ghost.object.id);
    if (!fly && hit.distance > 325) {
        hit.id = 0;
    }
    return hit;
}

bool Sandbox::canStand(Vec3 base, double height, double angle) const {
    if (!clearsSlope(room, base + Vec3{0, 0, height}, playerRadius)) {
        return false;
    }
    for (const auto& s : room.shell) {
        if (touchesPlayer(base, height, s)) {
            return false;
        }
    }
    const Pose door{room.hinge, angle};
    // The player can be across the room while the building camera hovers
    // in the doorway. Pause the swing until both are clear of the leaf.
    if (fly && !cameraClear(door.local(view.pos), room.door)) {
        return false;
    }
    const Vec3 doorLocal = door.local(base);
    for (const auto& s : room.door) {
        if (touchesPlayer(doorLocal, height, s)) {
            return false;
        }
    }
    for (const auto& [id, o] : state.objects) {
        if (o.stored || id == ghost.object.id || lifted(id) || walkOver(o)) {
            continue;
        }
        const Vec3 local = o.pose.local(base);
        for (const auto& s : shapes(o)) {
            if (touchesPlayer(local, height, s)) {
                return false;
            }
        }
    }
    return true;
}

void Sandbox::movePlayer(double seconds, Motion m) {
    Vec3 wish = Vec3{m.forward, m.right, fly ? m.up : 0}.rotated(view.yaw);
    double speed = m.precise ? 44 : (m.fast ? 435 : (fly ? 218 : (crouched ? 96 : 186)));
    Vec3 step = wish * (seconds * speed / std::max(1., wish.length()));
    if (fly) {
        auto freePoint = [&](Vec3 p) {
            return p.z >= 9 && p.z <= room.height - 6 &&
                   clearsSlope(room, p + Vec3{0, 0, cameraRadius}, cameraRadius) && cameraClear(p, room.shell) &&
                   cameraClear(Pose{room.hinge, doorYaw}.local(p), room.door);
        };
        for (Vec3 axis : {Vec3{step.x, 0, 0}, Vec3{0, step.y, 0}, Vec3{0, 0, step.z}}) {
            if (freePoint(view.pos + axis)) {
                view.pos = view.pos + axis;
            }
        }
    } else {
        const auto ridge = room.ridge();
        const double height = crouched ? 108 : 174;
        for (Vec3 axis : {Vec3{step.x, 0, 0}, Vec3{0, step.y, 0}}) {
            Vec3 target{feet.x + axis.x, feet.y + axis.y, 0};
            // Step onto the curb with the whole footprint, checking the
            // raised head against the actual stair above before advancing.
            if (touchesPlayer(target, height, ridge)) {
                target.z = ridge.size.z;
            }
            if ((axis.x || axis.y) && canStand(target, height, doorYaw)) {
                feet = target;
            }
        }
        const double delta = feet.z + (crouched ? 94. : 159.) - view.pos.z;
        const double limit =
            seconds * (crouched && feet.x < room.stairWallX && std::abs(delta) <= ridge.size.z + .01 ? 68 : 350);
        view.pos = {feet.x, feet.y, view.pos.z + std::clamp(delta, -limit, limit)};
    }
}

bool Sandbox::fitsRoom(const Object& candidate) const {
    if (candidate.pose.pos.z < -.01) {
        return false;
    }
    // Hidden bridge piers still reserve their footprint. A load must have
    // the same outcome regardless of the struts in the previous layout.
    const bool raisedBridge = isBridge(candidate.key) && candidate.pose.pos.z >= levelHeight(candidate.key) - .001;
    const auto& envelope = raisedBridge ? bridgeModels.at(candidate.key)[3] : shapes(candidate);
    for (const auto& shape : envelope) {
        Box box(candidate.pose, shape);
        if (shape.roadbed) {
            // Preserve the same train headroom that the railway graph uses
            // at overpasses, following each section of sloping track.
            const double extra = (trainClearance - shape.size.z) * .5;
            box.h.z += extra;
            box.c.z += extra;
        }
        if (!box.withinPlan(room) || box.hitsSolid({}, room.shell)) {
            return false;
        }
    }
    return true;
}

bool Sandbox::intersects(const Object& candidate) const {
    const auto& model = shapes(candidate);
    if (!fitsRoom(candidate) || overlapsSolid(candidate.pose, model, {room.hinge, doorYaw}, room.door)) {
        return true;
    }
    if (!walkOver(candidate)) {
        for (const auto& a : model) {
            if (touchesPlayer(candidate.pose.local(feet), crouched ? 108 : 174, a)) {
                return true;
            }
        }
    }
    for (const auto& [id, o] : state.objects) {
        // Scenery can be fitted later. Neither a post nor its crossbar can
        // veto a rail edit. The graph still checks every rail and building.
        if (o.stored || id == candidate.id || lifted(id) || (o.vehicle() && !o.onFloor()) ||
            (candidate.rail() && (o.rail() || o.strut()))) {
            continue;
        }
        const auto& a = bounds.at(candidate.key);
        const auto& b = bounds.at(o.key);
        if ((candidate.pose.world(a.center) - o.pose.world(b.center)).length() >
            (a.size.length() + b.size.length()) * .5) {
            continue;
        }
        if (!seated(candidate, o) && overlapsSolid(candidate.pose, model, o.pose, shapes(o))) {
            return true;
        }
    }
    return false;
}

// Drop supported props as part of the same edit as removing or moving
// their base. Leave deliberately raised toys and railway assemblies alone.
void Sandbox::settleAbove(const Object& support, const std::set<Id>& exclude) {
    std::vector<Object*> above;
    for (auto& [id, o] : state.objects) {
        if (!o.stored && id != support.id && !exclude.contains(id) && !o.rail() && !o.vehicle() && o.pose.pos.z > support.pose.pos.z) {
            above.push_back(&o);
        }
    }
    std::sort(above.begin(), above.end(), [](auto a, auto b) { return a->pose.pos.z < b->pose.pos.z; });
    auto clearance = [&](const Object& top, Pose pose, const Shapes& bases, bool fixed = false) {
        double drop = 1e6;
        for (const auto& b : bases) {
            if (!b.solid || (fixed && !b.shelf)) {
                continue;
            }
            const Box lower(pose, b);
            for (const auto& a : shapes(top)) {
                if (a.solid) {
                    const Box upper(top.pose, a);
                    const double dz = (upper.c.z - upper.h.z) - (lower.c.z + lower.h.z);
                    if (dz >= -.1 && upper.overlapsXY(lower)) {
                        drop = std::min(drop, dz);
                    }
                }
            }
        }
        return drop;
    };
    std::vector<Object> displaced{support};
    for (Object* o : above) {
        if (std::none_of(displaced.begin(), displaced.end(),
                         [&](const auto& base) { return clearance(*o, base.pose, shapes(base)) < .2; })) {
            continue;
        }
        // The top of the built-in ledge can catch the rest of a stack.
        double drop = std::min(o->pose.pos.z, clearance(*o, {}, room.shell, true));
        for (const auto& [id, other] : state.objects) {
            if (id != o->id && !other.stored && !other.vehicle()) {
                drop = std::min(drop, clearance(*o, other.pose, shapes(other)));
            }
        }
        if (drop <= .1) {
            continue;
        }
        Object landed = *o;
        landed.pose.pos.z -= drop;
        if (!intersects(landed)) {
            displaced.push_back(*o);
            *o = landed;
        }
    }
}

// A bumper-sized box includes the tires. The normal train model only
// marks the body solid, which would let wheels pass through low rails.
bool Sandbox::truckClear(const Object& truck) const {
    const Box body(truck.pose, {{0, 0, 3.4}, {17.2, 6.8, 6.8}, 0});
    if (!body.withinPlan(room) || body.hitsSolid({}, room.shell) ||
        body.hitsSolid({room.hinge, doorYaw}, room.door)) {
        return false;
    }
    for (const auto& [id, other] : state.objects) {
        if (id == truck.id || other.stored || lifted(id) || floorRamp(other.key)) {
            continue;
        }
        if (other.vehicle()) {
            if (trainConflict(truck.vehicleSample(graph), other.vehicleSample(graph))) {
                return false;
            }
            continue;
        }
        const auto& limit = bounds.at(other.key);
        if ((body.c - other.pose.world(limit.center)).length() <= body.h.length() + limit.size.length() / 2 &&
            body.hitsSolid(other.pose, shapes(other))) {
            return false;
        }
    }
    return true;
}

Proposal Sandbox::proposeVehicle(Object o, Cursor seat) const {
    Proposal p;
    p.object = o;
    p.object.at = seat;
    const Sample s = graph.sample(seat);
    p.object.pose = {s.pos + Vec3{0, 0, railTop}, deg(std::atan2(s.tangent.y, s.tangent.x))};
    p.pitch = deg(std::asin(std::clamp(s.tangent.z, -1., 1.)));
    for (const auto& [id, other] : state.objects) {
        if (other.stored || id == o.id || !other.vehicle() || lifted(id)) {
            continue;
        }
        if (trainConflict(other.vehicleSample(graph), s)) {
            p.reason = "Leave space for the train";
            return p;
        }
    }
    p.valid = true;
    return p;
}

Proposal Sandbox::propose(Object o, bool exact) const {
    Proposal p;
    p.object = o;
    if (o.vehicle()) {
        const bool truck = cargoTruck(o.key);
        auto at = graph.nearest(o.pose.pos, truck ? railWidth / 2 + 1 : 11);
        if (!at || (truck && !magnet)) {
            p.object.at = {};
            if (truck && std::abs(o.pose.pos.z) <= .11) {
                p.object.pose.pos.z = 0;
                p.valid = truckClear(p.object);
                if (!p.valid) {
                    p.reason = "Find clear floor space";
                }
                return p;
            }
            p.reason = truck ? "Aim at the floor or a rail" : "Aim at a rail";
            return p;
        }
        if (std::cos(rad(o.pose.yaw)) < 0) {
            at->facing *= -1;
        }
        return proposeVehicle(o, *at);
    }
    if (groundOnly(o.key) && std::abs(o.pose.pos.z) > .001) {
        p.reason = "Place this piece on the floor";
        return p;
    }
    if (o.rail()) {
        const auto snap = placementGraph().snap({o.id, o.key, o.pose, o.branch}, exact ? 0 : 13);
        p.object.pose = snap.pose;
        p.connections = snap.connections;
        if (!snap.valid) {
            p.reason = "Track obstructed";
            return p;
        }
    }
    if (intersects(p.object)) {
        p.reason = "Needs clear space";
        return p;
    }
    p.valid = true;
    return p;
}

// Turn the opening along a lower line crossing the centre of this support.
// The saddle can carry the top line across or along the lower one.
void Sandbox::faceUnderpass(Pose& pose, Id newTrack) const {
    if (auto at = graph.nearest(pose.pos, 1); at && (!newTrack || at->id == newTrack)) {
        const Vec3 tangent = graph.sample(*at).tangent;
        const double turn = std::remainder(deg(std::atan2(tangent.y, tangent.x)) - pose.yaw, 180.);
        if (std::abs(turn) > 10) {
            pose.yaw += turn;
        }
    }
}

// Only the top of a trestle is a magnetic seat. Looking through the
// opening or at the side of a leg must leave the lower line accessible.
std::optional<Pose> Sandbox::strutTop(double range) const {
    const Vec3 dir = view.forward();
    std::optional<Pose> result;
    for (const auto& [id, o] : state.objects) {
        if (o.stored || !o.strut() || lifted(id)) {
            continue;
        }
        const Pose& column = o.pose;
        const Vec3 top{0, 0, levelHeight(o.key)};
        if (rayBox(column.local(view.pos) - top, dir.rotated(-column.yaw), {5, 2 * columnOffset + 4, 3}, range)) {
            result = Pose{column.world(top), column.yaw};
        }
    }
    return result;
}

// Compare targets in 3D against the cursor ray. A deck, cable or lower
// railway can be in front of the socket or foot the player is pointing at.
std::optional<Pose> Sandbox::strutTarget(Id skip, std::optional<Pose>& joint) const {
    const Vec3 dir = view.forward();
    const double limit = fly ? 1000 : 310;
    std::optional<Pose> anchor;
    double best = 6;
    auto offer = [&](Vec3 aim, Vec3 center, double yaw, bool divider = false) {
        const Vec3 delta = aim - view.pos;
        const double depth = delta.dot(dir);
        if (depth <= 0 || depth > limit) {
            return;
        }
        const double distance = (delta - dir * depth).length();
        if (distance < best || (divider && anchor && !joint && distance == best)) {
            joint = divider ? std::optional<Pose>{{center, yaw}} : std::nullopt;
            best = distance;
            anchor = Pose{{center.x, center.y, 0}, yaw};
        }
    };
    for (const auto& [id, o] : state.objects) {
        if (o.stored || id == skip) {
            continue;
        }
        if (o.strut()) {
            for (double y : {-columnOffset, 0., columnOffset}) {
                offer(o.pose.world({0, y, levelHeight(o.key)}), o.pose.pos, o.pose.yaw);
            }
        } else if (o.rail() && !groundOnly(o.key)) {
            const auto& def = rails().at(o.key);
            if (isBridge(o.key) && o.pose.pos.z >= levelHeight(o.key) - .001) {
                for (double x : bridgeBearings(o.key, def.paths.front().length)) {
                    const Vec3 foot = o.pose.world({x, 0, -levelHeight(o.key)});
                    offer(o.pose.world({x, 0, 1}), foot, o.pose.yaw);
                    for (double y : {-columnOffset, 0., columnOffset}) {
                        offer(o.pose.world({x, y, -levelHeight(o.key)}), foot, o.pose.yaw);
                    }
                }
                const Vec3 middle = o.pose.world({def.paths.front().length / 2, 0, 1});
                offer(middle, middle, o.pose.yaw);
            }
            for (const auto& port : def.ports) {
                const Vec3 point = o.pose.world(port.pos);
                if (point.z >= metric::rise - .001) {
                    offer(point + Vec3{0, 0, 1}, point, o.pose.yaw + port.yaw, true);
                }
            }
        }
    }
    if (anchor) {
        anchor->pos.z = shelfBelow(anchor->pos);
        faceUnderpass(*anchor);
        std::vector<const Object*> stack;
        for (const auto& [id, o] : state.objects) {
            if (id != skip && !o.stored && o.strut() &&
                std::hypot(o.pose.pos.x - anchor->pos.x, o.pose.pos.y - anchor->pos.y) < .001) {
                stack.push_back(&o);
            }
        }
        // Replacing a lower strut should fill the gap under the next tier.
        std::sort(stack.begin(), stack.end(),
                  [](const Object* a, const Object* b) { return a->pose.pos.z < b->pose.pos.z; });
        for (const auto* support : stack) {
            const auto& tier = support->pose;
            anchor->yaw = tier.yaw;
            if (tier.pos.z > anchor->pos.z + .001) {
                break;
            }
            anchor->pos.z = std::max(anchor->pos.z, tier.pos.z + levelHeight(support->key));
        }
    }
    return anchor;
}

double Sandbox::shelfBelow(Vec3 point) const {
    double height = 0;
    for (const auto& shelf : room.shell) {
        if (!shelf.shelf) {
            continue;
        }
        const Vec3 local = (point - shelf.center).rotated(-shelf.yaw);
        if (std::abs(local.x) <= shelf.size.x / 2 && std::abs(local.y) <= shelf.size.y / 2) {
            height = std::max(height, shelf.center.z + shelf.size.z / 2);
        }
    }
    return height;
}

bool Sandbox::raiseLedgeItems(Layout& layout) const {
    // Earlier rooms put the wood at exactly half ceiling height. Only lift
    // objects resting on that plane, never a floor-built approach crossing it.
    const double oldTop = room.height / 2, rise = room.ledgeHeight() - oldTop;
    if (rise < .001) {
        return false;
    }
    std::vector<Id> track;
    std::vector<Object*> posts;
    bool changed = false;
    for (auto& [id, o] : layout.objects) {
        if (o.stored || o.vehicle() || o.pose.pos.z < oldTop - .001 || !shelfBelow(o.pose.pos)) {
            continue;
        }
        if (o.strut()) {
            posts.push_back(&o);
        } else if (std::abs(o.pose.pos.z - oldTop) < .001) {
            if (o.rail()) {
                track.push_back(id);
            } else {
                o.pose.pos.z = room.ledgeHeight();
            }
            changed = true;
        }
    }
    // Move an old shelf-built line as a unit, preserving every vehicle cursor.
    if (!track.empty()) {
        for (Id id : layout.network().connected(track)) {
            layout.objects.at(id).pose.pos.z += rise;
        }
    }
    // Match the original column bases before translating any upper tiers.
    for (auto* base : posts) {
        if (std::abs(base->pose.pos.z - oldTop) >= .001) {
            continue;
        }
        const Vec3 foot = base->pose.pos;
        for (auto* post : posts) {
            const Vec3 delta = post->pose.pos - foot;
            if (std::hypot(delta.x, delta.y) < .001 && std::abs(std::remainder(delta.z, railRise)) < .001) {
                post->pose.pos.z += rise;
                changed = true;
            }
        }
    }
    return changed;
}

// Loaded and empty toys have identical sockets and cursors. Keep the original
// intact until drop so cancelling, saving mid-drag and undo all retain one crate.
bool Sandbox::takeCargo(Id id) {
    const auto* source = state.get(id);
    if (holding() || !source || !carriesCrate(source->key)) {
        return false;
    }
    if (source->running) {
        notice("Stop the cargo truck first");
        return false;
    }
    if (!retrieve("alpine.crate")) {
        return false;
    }
    cargoSource = id;
    project();
    notice("Place the crate on a truck, at the mountain or on the floor");
    return true;
}

bool Sandbox::aimCargo(const Hit& hit) {
    const auto* destination = state.get(hit.id);
    if (!destination || hit.distance > (fly ? 1000 : 310) ||
        (!cargoTruck(destination->key) && !mountainBase(destination->key))) {
        return false;
    }
    const bool truck = cargoTruck(destination->key);
    const Part model = part(*destination);
    const Vec3 seat = truck                           ? Vec3{-3.5, 0, 4 * metric::vehicleScale}
                      : alpineLodge(destination->key) ? Vec3{20.5, 8.5, 26 * metric::verticalScale}
                                                      : Vec3{21.6, 9.7, mountainRise + 1.31};
    Proposal p;
    p.object = ghost.object;
    p.pitch = model.pitch;
    p.object.pose = {model.pose.world(untilt(seat, -model.pitch, 0)), model.pose.yaw};
    if (destination->running) {
        p.reason = "Stop the truck first";
    } else if (carriesCrate(destination->key) && cargoSource != hit.id) {
        p.reason = truck ? "Truck full" : "Empty the tray first";
    } else {
        p.valid = true;
        p.seated = true;
        cargoDestination = hit.id;
    }
    ghost = std::move(p);
    return true;
}

bool Sandbox::deliverCargo(const Object& crate) {
    auto* target = active(cargoDestination);
    if (!target) {
        return false;
    }
    if (cargoDestination != cargoSource) {
        checkpoint();
        if (cargoSource) {
            auto& source = state.objects.at(cargoSource);
            source.key = cargoState(source.key, false);
        } else if (crate.id) {
            const auto old = state.objects.at(crate.id);
            state.objects.erase(crate.id);
            settleAbove(old);
        }
        target->key = cargoState(target->key, true);
    }
    selected = target->id;
    const bool truck = cargoTruck(target->key);
    clearHand();
    rebuild();
    notice(truck ? "Truck loaded" : "Crate delivered to the tray below");
    return true;
}

void Sandbox::project() {
    Object o = ghost.object;
    if (!heldStrut.empty()) {
        o.key = heldStrut;
    }
    const Vec3 dir = view.forward();
    const Hit h = trace(view.pos, dir, o.id, !o.vehicle(), o.rail() || o.vehicle());
    const double limit = fly ? 1000 : 310;
    const bool aiming = magnet && !reach && !nudge.length();
    const bool bridge = isBridge(o.key);
    cargoDestination = 0;
    if (paste.empty() && aiming && o.key == "alpine.crate" && aimCargo(trace(view.pos, dir, o.id))) {
        return;
    }
    // Bare mountains only offer a placement pose. Their shelf never consumes
    // a graph socket and cannot carry a vehicle until actual track is fitted.
    if (paste.empty() && aiming && !raise && mountainBase(o.key)) {
        const double height = summitHeight(o.key);
        if (const auto joint =
                graph.aimedPort(view.pos, dir, std::min(limit, h.distance), o.id, "standard", height)) {
            o.pose = mountainAt(o.key, {joint->pos, joint->yaw});
            ghost = propose(o, true);
            ghost.seated = true;
            return;
        }
    }
    if (const auto* mountain = state.get(h.id); paste.empty() && aiming && !raise && h.distance <= limit &&
                                                mountain && mountainBase(mountain->key) && o.rail() &&
                                                !groundOnly(o.key)) {
        const auto summit = summitPose(*mountain);
        const auto& def = rails().at(o.key);
        const auto& path = def.paths.front();
        const bool approach = fitsSummit(def, summit.pos.z);
        const auto& entry = def.ports[approach || flipped ? path.to : path.from];
        if (approach || !graph.nearest(summit.world({4, 0, 0}), 1.)) {
            o.pose = attach({summit.pos, summit.yaw + (approach ? 180 : 0)}, entry);
            ghost = propose(o, true);
            ghost.seated = true;
            return;
        }
    }
    if (paste.empty() && aiming && o.rail() && !isTower(o.key)) {
        const auto& def = rails().at(o.key);
        const auto& primary = def.paths.front();
        const bool fromTop = flipped || o.key == "alpine.end";
        const auto& entry = def.ports[fromTop ? primary.to : primary.from];
        const double range = std::min(limit, h.distance);
        // A floor projection loses an entire storey and shifts the cursor
        // sideways. Mate to the actual open socket before applying the grid.
        const double foot = mountainFoot(o.key);
        const std::optional<double> height =
            (raise || foot) ? std::optional<double>(raise + (bridge ? levelHeight(o.key) : foot + entry.pos.z))
                            : std::nullopt;
        const auto socket = graph.aimedPort(view.pos, dir, range, o.id, entry.type, height);
        if (socket && (socket->pos.z > .001 || (flipped && !isIncline(o.key)))) {
            const auto& path = incomingRoute(def, socket->pos.z);
            o.pose =
                attach(*socket,
                       def.ports[(fromTop || (alpineCurl(o.key) && socket->pos.z > .001)) ? path.to : path.from]);
            ghost = propose(o, true);
            return;
        }
        // The arch itself is a much easier target than the narrow seam.
        // Its other end faces the curl, which can still be fitted later.
        if (!raise && !flipped && !socket && foot == metric::rise) {
            const auto hit = trace(view.pos, dir, o.id, false, true);
            const auto* hill = state.get(hit.id);
            if (hill && hit.distance <= limit && hill->key == "alpine.hill" && !linked(hill->id, 1)) {
                const auto& crown = rails().at(hill->key).ports[1];
                o.pose = attach({hill->pose.world(crown.pos), hill->pose.yaw + crown.yaw}, entry);
                ghost = propose(o, true);
                return;
            }
        }
        if (!raise && !socket && !groundOnly(o.key)) {
            if (const auto seat = strutTop(range)) {
                o.pose = onTrestle(*seat, o.key, spin - (o.id ? state.objects.at(o.id).pose.yaw : 0.));
                if (flipped) {
                    o.pose = attach({seat->pos, o.pose.yaw}, entry);
                }
                ghost = propose(o, true);
                ghost.seated = true;
                return;
            }
        }
    }
    // A build camera can sit between stacked lines. A minimum reach of
    // 25 cm would project the held train through the rail under the cursor.
    const double minReach = o.vehicle() ? 0. : 25.;
    Vec3 target = view.pos + dir * std::clamp(std::min(h.distance, limit) + reach, minReach, limit);
    if (!o.vehicle()) {
        double floor = 0;
        // The collision slab sits a millimetre below the visible floorboards.
        // Aim at the actual rail plane so an existing joint stays under the cursor.
        if (h.id == 0 && !reach && std::abs(target.z) <= .11 && dir.z < -.01) {
            target = target - dir * (target.z / dir.z);
        }
        if ((h.id > 0 || h.shelf) && h.distance <= limit && std::abs(reach) < .1) {
            floor = h.top;
            const Object* support = state.get(h.id);
            if (support && support->bin()) {
                floor = support->pose.pos.z + 34;
            } else if (support && support->strut()) {
                floor = support->pose.pos.z + levelHeight(support->key);
            }
        }
        target.z = floor;
    }
    if (grid && !o.vehicle()) {
        target.x = std::round(target.x / 5) * 5;
        target.y = std::round(target.y / 5) * 5;
    }
    if (!paste.empty()) {
        std::optional<Pose> aligned;
        if (aiming && !raise && !anchorPorts.empty()) {
            const auto& root = (moveSource.empty() ? clipboard : moveSource).front().object;
            double best = 1e6;
            for (const auto& port : anchorPorts) {
                auto socket = placementGraph().aimedPort(view.pos, dir, std::min(limit, h.distance), 0,
                                                         port.type, std::nullopt);
                if (!socket) {
                    continue;
                }
                const auto anchor = attach(*socket, port);
                const double turn = std::abs(std::remainder(anchor.yaw - root.pose.yaw - spin, 360.));
                if (turn < best) {
                    best = turn;
                    aligned = anchor;
                }
            }
        }
        projectPaste(target + nudge + Vec3{0, 0, raise}, aligned);
        return;
    }
    const double lift = bridge ? levelHeight(o.key) : target.z == 0 ? mountainFoot(o.key) : 0.;
    o.pose = {target + nudge + Vec3{0, 0, raise + lift}, spin};
    if (flipped) {
        // Even away from a socket, keep the chosen end under the cursor.
        const auto& def = rails().at(o.key);
        const auto& entry = def.ports[def.paths.front().to];
        o.pose = attach({o.pose.pos + Vec3{0, 0, entry.pos.z}, spin}, entry);
    }
    if (isTower(o.key)) {
        // Aim with the centre of the arch. The model origin remains at the
        // end of its footprint so saved poses and upper sockets stay fixed.
        Vec3 center = o.pose.pos;
        bool aligned = false;
        if (magnet && std::abs(center.z) < .001) {
            if (const auto at = graph.nearest(center, railWidth / 2 + 2)) {
                const Sample rail = graph.sample(*at);
                if (std::abs(rail.pos.z) < .001) {
                    center = rail.pos;
                    o.pose.yaw = deg(std::atan2(rail.tangent.y, rail.tangent.x));
                    aligned = true;
                }
            }
        }
        o.pose.pos = center - Vec3{towerHalfSpan, 0, 0}.rotated(o.pose.yaw);
        // An upper socket nearby mustn't drag a tower along the floor line.
        ghost = propose(o, aligned || !magnet);
        ghost.alignedToTrack = aligned;
        return;
    }
    if (aiming && o.strut() && !raise) {
        std::optional<Pose> joint;
        if (auto anchor = strutTarget(o.id, joint)) {
            o.pose = *anchor;
            // Work from the actual surface or existing stack, not the room floor.
            // A classic summit is three modern tiers plus a single short foot.
            const double gap = joint ? joint->pos.z - anchor->pos.z : 0.;
            const auto wholeTiers = [](double h) {
                return h >= metric::rise - .001 && std::abs(std::remainder(h, metric::rise)) < .001;
            };
            const bool addFoot = !isPlinth(o.key) && (!o.id || levelHeight(o.key) == metric::rise) &&
                                 wholeTiers(gap - metric::plinth);
            if (!o.id && (addFoot || wholeTiers(gap)) && levelHeight(o.key) == railRise) {
                o.key = "metric." + o.key;
            }
            if (addFoot) {
                o.pose.pos.z += metric::plinth;
            }
            ghost = propose(o, true);
            if (addFoot) {
                ghost.platform = *anchor;
                if (!propose({o.id, plinthFor(o.key), *anchor}, true).valid) {
                    ghost.valid = false;
                    ghost.reason = "Clear the platform base";
                }
            }
            ghost.joint = joint;
            ghost.seated = true;
            return;
        }
        faceUnderpass(o.pose);
    }
    ghost = propose(o, !magnet);
}

bool Sandbox::retrieve(const std::string& key, Id moving) {
    if (!catalogue.count(key) || (!moving && fittedStation(key))) {
        return false;
    }
    Object o{0, key};
    o.role = catalogue.at(key).role;
    if (moving) {
        auto it = state.objects.find(moving);
        if (it == state.objects.end() || it->second.key != key) {
            return false;
        }
        o = it->second;
        if (!o.stored && o.rail() && occupied(moving)) {
            notice("Move the train off this track first");
            return false;
        }
        // A single picked car travels loose. The other cars stay in the
        // original layout until placement succeeds.
        o.parent = 0;
    }
    panel = Panel::None;
    watch = 0;
    clearHand();
    clearMarks();
    ghost.object = o;
    if (o.strut() && !o.id) {
        heldStrut = o.key;
    }
    spin = o.vehicle() && !o.onFloor() ? (o.at.facing < 0 ? 180 : 0) : o.pose.yaw;
    ghost.object.stored = false;
    ghost.object.running = false;
    ghost.object.speedBias = ghost.object.roll = 0;
    toastTime = 0;
    project();
    return true;
}

// Preserve the rail ID and local distances so a train at the old summit
// stays seated. A single undo recovers the original bundled mountain.
bool Sandbox::releaseSummit(Id id) {
    Object* old = active(id);
    if (!old || old->key != "mountain" || holding() || state.next > 8192) {
        return false;
    }
    checkpoint();
    Object support{state.next++, "mountain.base", old->pose};
    state.objects[support.id] = support;
    old->key = "mountain.stop";
    old->pose = summitPose(support);
    clearMarks();
    selected = lastTrack = id;
    rebuild();
    notice("Summit track detached     /     E  move     Del  store");
    return true;
}

bool Sandbox::fitPlatforms(Id id) {
    const auto* station = active(id);
    if (!station || mouldKey(station->key) != "grand.hall" || holding()) {
        return false;
    }
    std::vector<Object> tracks;
    for (double y : {-halfRun, 0., halfRun}) {
        // Preserve existing hand-laid track, including short sections.
        if (graph.nearest(station->pose.world({longRun / 2, y, 0}), .001)) {
            continue;
        }
        const Pose pose{station->pose.world({0, y, 0}), station->pose.yaw};
        tracks.push_back({state.next + int(tracks.size()), "long", pose});
        if (!propose(tracks.back(), true).valid) {
            notice("Clear the space underneath the station first");
            return false;
        }
    }
    if (tracks.empty() || tracks.back().id > 8192) {
        notice(tracks.empty() ? "No empty platform bays" : "Layout is full");
        return false;
    }
    checkpoint();
    for (auto& track : tracks) {
        state.objects.emplace(track.id, track);
        ++state.next;
    }
    selected = lastTrack = id;
    buildPath = 0;
    rebuild();
    notice("Lower tracks are separate     /     Select a rail to move or store it");
    return true;
}

bool Sandbox::swapTurnout(Id id) {
    const Object* old = state.get(id);
    if (!old || holding() || occupied(id)) {
        notice("Clear the track before swapping");
        return false;
    }
    const auto profile = railProfile(old->key);
    Proposal best;
    if (isBridge(old->key)) {
        // The through line fits in either direction. Prefer the orientation
        // and hand which connect the extra socket to an existing open branch.
        for (bool reversed : {false, true}) {
            Pose pose = old->pose;
            if (reversed) {
                pose = {pose.world({longRun, 0}), pose.yaw + 180};
            }
            for (const char* hand : {"left", "right"}) {
                const auto attempt = propose({id, hand, pose}, true);
                if (attempt.valid && (!best.valid || attempt.connections > best.connections)) {
                    best = attempt;
                }
            }
        }
    } else if (railFamily(old->key) == old->key && (profile == "left" || profile == "right")) {
        const auto key = grayTrack(old->key) ? "gray.fork.y" : "fork.y";
        best = propose({id, key, old->pose, int(profile == "right")}, true);
    } else if (profile == "fork.y") {
        const auto key = grayTrack(old->key) ? "gray.fork.three" : "fork.three";
        best = propose({id, key, old->pose, old->branch + 1}, true);
    }
    if (!best.valid) {
        notice("No room for the switch");
        return false;
    }
    if (!commit(best)) {
        return false;
    }
    if (isThreeWay(best.object.key)) {
        notice(std::string("3-way fork fitted  /  Route ") + forkRoutes[best.object.branch]);
    }
    return true;
}

bool Sandbox::commit(Proposal placement) {
    if (!placement.valid) {
        notice(placement.reason);
        return false;
    }
    if (placement.object.key == "alpine.crate" && cargoDestination) {
        return deliverCargo(placement.object);
    }
    const int newObjects = int(!placement.object.id) + int(placement.platform.has_value());
    if (state.next + newObjects > 8193) {
        notice("Layout is full");
        return false;
    }
    checkpoint();
    if (placement.platform) {
        const Id id = state.next++;
        state.objects.emplace(id, Object{id, plinthFor(placement.object.key), *placement.platform});
    }
    if (cargoSource) {
        auto& origin = state.objects.at(cargoSource);
        origin.key = cargoState(origin.key, false);
    }
    auto& o = placement.object;
    std::optional<Object> old;
    if (!o.id) {
        o.id = state.next++;
    } else if (state.get(o.id)) {
        old = state.objects.at(o.id);
    }
    state.objects[o.id] = o;
    if (old && o.vehicle()) {
        separateVehicles({o.id});
    }
    if (old && !old->rail() && !old->vehicle()) {
        settleAbove(*old);
    }
    clearMarks();
    selected = o.id;
    if (o.rail() || mountainBase(o.key)) {
        lastTrack = o.id;
    }
    clearHand();
    rebuild(o.rail() ? o.id : 0);
    if (cargoTruck(o.key)) {
        notice(o.onFloor() ? "M  drive truck     /     Line up with a floor ramp to join the railway"
                           : "M  drive truck     /     T  auto motor     /     Right-click  options");
    } else if (o.vehicle()) {
        notice(o.motor() ? "T  start motor     /     V  camera" : "K  couple behind a locomotive");
    } else if (selectablePaths(o.key)) {
        // Continue the line just connected, including any of the tower's three routes.
        const auto& paths = rails().at(o.key).paths;
        int route = 0;
        for (int i = 0; i < static_cast<int>(paths.size()); ++i) {
            if (linked(o.id, paths[i].from) != linked(o.id, paths[i].to)) {
                route = i;
                break;
            }
        }
        selectPath(o, route);
    } else if (isPlinth(o.key)) {
        notice("F  stack three struts to reach the classic summit");
    } else if (o.strut()) {
        notice("F  stack another strut");
    } else if (floorRamp(o.key)) {
        notice(placement.connections ? "Drive the truck over the low end to enter or leave the track"
                                     : "F  extend from the track end");
    } else if (alpineCurl(o.key)) {
        notice("F  add tunnel hill     /     E  switch the lower end");
    } else if (o.key == "alpine.hill") {
        notice(linked(o.id, 1) ? "F  add the mountain curl" : "F  add the mountain ramp");
    } else if (mountainBase(o.key)) {
        notice("F  add green end stop     /     Hold a track and press F to continue");
    } else if (continuesDownhill(o)) {
        notice(o.key == "alpine.extension" ? "F  add the mountain ramp" : "F  add the tunnel hill");
    } else if (mountainRamp(o.key) && !linked(o.id, 1)) {
        notice("F  add the Mountain at the summit");
    } else if (o.key == "mountain") {
        notice(linked(o.id, 0) ? "Summit stop     /     X  reverse     T  restart" : "F  add Mountain incline");
    } else if (o.rail()) {
        notice(placement.connections >= 2 ? "Both ends connected" : "F  extend with another piece");
    }
    return true;
}
bool Sandbox::place() {
    if (!holding()) {
        return false;
    }
    project();
    return paste.empty() ? commit(ghost) : commitPaste();
}
bool Sandbox::linked(Id track, int port) const {
    return std::any_of(graph.links().begin(), graph.links().end(), [&](const Link& l) {
        return (l.a == track && l.portA == port) || (l.b == track && l.portB == port);
    });
}

void Sandbox::selectPath(const Object& track, int index) {
    lastTrack = track.id;
    buildPath = index;
    const bool across = (index == 0) != (railProfile(track.key) == "crossing");
    static const char* platforms[] = {"Platform 1", "Platform 2", "Upper track"};
    static const char* towerRoutes[] = {"Middle across arch", "Middle along arch", "Top arch"};
    static const char* junction[] = {"Left curve", "Right curve", "Across junction"};
    const std::string label = isThreeWay(track.key)                 ? forkRoutes[index]
                              : isTee(track.key)                    ? junction[index]
                              : mouldKey(track.key) == "grand.hall" ? "Upper track"
                              : isTower(track.key)                  ? towerRoutes[index]
                              : tunnelHill(track.key)               ? (index == 0 ? "Lower track" : "Upper track")
                              : mouldKey(track.key) == "grand.station" ? platforms[index]
                              : track.key == "city" ? (index == 0 ? "Through arch" : "Across plaza")
                                                    : (across ? "Across" : "Along");
    notice(label + "     /     F  extend     RMB  choose track");
}

const Object* Sandbox::summitAt(Vec3 crest) const {
    for (const auto& [id, o] : state.objects) {
        if (!o.stored && mountainBase(o.key) && (summitPose(o).pos - crest).length() < .001) {
            return &o;
        }
    }
    return nullptr;
}

// The mountain is scenery, so an approach fitted to a bare summit has
// two open sockets. Continue from the foot just as with a fitted end stop.
bool Sandbox::continuesDownhill(const Object& ramp) const {
    if (!mountainFoot(ramp.key) || linked(ramp.id, 0)) {
        return false;
    }
    if (linked(ramp.id, 1)) {
        return true;
    }
    return summitAt(ramp.pose.world(rails().at(ramp.key).ports[1].pos)) != nullptr;
}

bool Sandbox::extend(bool flip) {
    if (!paste.empty()) {
        notice("Place or cancel the selection first");
        return false;
    }
    const Object* picked = state.get(selected);
    if (picked && picked->strut() && isBridge(ghost.object.key) && !ghost.object.id) {
        Object span = ghost.object;
        Pose seat = picked->pose;
        seat.pos.z += levelHeight(picked->key);
        span.pose = onTrestle(seat, span.key, spin + (flip ? 180. : 0.));
        return commit(propose(span, true));
    }
    if (picked && picked->strut() && (!holding() || (ghost.object.strut() && !ghost.object.id))) {
        Object next{0, holding() ? ghost.object.key : picked->key, picked->pose};
        if (!holding() && isPlinth(picked->key)) {
            next.key = picked->key == "metric.plinth.gray" ? "metric.strut" : "metric.support";
        }
        next.pose.pos.z += levelHeight(picked->key);
        return commit(propose(next, true));
    }
    const Object* base = state.get(lastTrack);
    if (!base || (holding() && state.get(ghost.object.id))) {
        return false;
    }
    if (mountainBase(base->key)) {
        if (holding() && !ghost.object.rail()) {
            return false;
        }
        const auto summit = summitPose(*base);
        const auto ramp = alpineLodge(base->key)      ? "alpine.approach"
                          : centeredSummit(base->key) ? "alpine.ridge"
                                                      : "alpine.summit";
        Object top{0, holding() ? ghost.object.key : (flip ? ramp : summitStop(*base))};
        const auto& def = rails().at(top.key);
        const auto& path = def.paths.front();
        const bool approach = fitsSummit(def, summit.pos.z);
        const int entry = approach || flipped || (holding() && flip) ? path.to : path.from;
        if (entry < 0) {
            return false;
        }
        top.pose = attach({summit.pos, summit.yaw + (approach ? 180 : 0)}, def.ports[entry]);
        return commit(propose(top, true));
    }
    if (!base->rail() || (holding() && !ghost.object.rail() && !mountainBase(ghost.object.key))) {
        return false;
    }
    const RailDef& source = rails().at(base->key);
    const auto& path = source.paths.at(selectablePaths(base->key) ? buildPath : base->branch);
    if (path.to < 0 && base->key != "mountain" && !floorRamp(base->key)) {
        notice("No exit on this track");
        return false;
    }
    // A descending ramp may have been connected high end first.
    const bool down = path.to < 0 || linked(lastTrack, path.to) || (!holding() && continuesDownhill(*base));
    const int exit = down ? path.from : path.to;
    if (linked(lastTrack, exit)) {
        notice("Both ends are already connected");
        return false;
    }
    const Port& out = source.ports.at(exit);
    if (out.type == "capped") {
        notice("Open the lower connector with E first");
        return false;
    }
    const Pose joint{base->pose.world(out.pos), base->pose.yaw + out.yaw};
    const bool classic = std::abs(joint.pos.z - mountainRise) < .001;
    const bool low = std::abs(joint.pos.z - metric::summit) < .001;
    // First F fits scenery beneath a crest. Selecting the crest again or
    // holding a rail lets the player continue above that same scenery.
    const bool crest = !holding() && exit == path.to && mountainRamp(base->key);
    std::string key = (selectablePaths(base->key) || floorRamp(base->key))
                          ? (grayTrack(base->key) ? "gray.short" : "short")
                          : base->key;
    if ((crest && classic) || (holding() && mountainBase(ghost.object.key))) {
        const auto* mountain = summitAt(joint.pos);
        if (holding() || !mountain) {
            const bool centered = base->key == "alpine.ridge" || railFamily(base->key) == "incline.mountain";
            const auto name = holding() ? ghost.object.key : (centered ? "mountain.peak" : "mountain.base");
            if (std::abs(summitHeight(name) - joint.pos.z) > .001) {
                notice("Match the summit height first");
                return false;
            }
            return commit(propose({0, name, mountainAt(name, joint)}, true));
        }
        key = summitStop(*mountain);
    } else if (crest && low) {
        // Older saved lower ramps can still reach the tall summit.
        key = summitAt(joint.pos) ? "mountain.stop" : "alpine.extension";
        flip = false;
    }
    bool descend = false;
    if (alpineCurl(base->key)) {
        key = exit == 1 ? "alpine.hill" : "metric.standard";
    } else if (base->key == "alpine.hill") {
        key = exit == 1 ? "alpine.ridge" : "alpine.end";
        descend = exit == 0;
    } else if (base->key == "alpine.extension" && exit == 0) {
        key = "alpine.approach";
        descend = true;
    } else if (mountainFoot(base->key) == metric::rise && exit == 0) {
        key = "alpine.hill";
        descend = true;
    } else if (base->key == "mountain") {
        key = "incline.mountain";
        descend = true;
    }
    Object o{0, holding() ? ghost.object.key : key};
    const auto& def = rails().at(o.key);
    const auto& incoming = incomingRoute(def, joint.pos.z);
    const bool reversed = !holding() && (descend || (canFlipTrack(o.key) && exit == path.from));
    const int entry = (flip || flipped || reversed) ? incoming.to : incoming.from;
    if (entry < 0 || def.ports[entry].type != out.type) {
        return false;
    }
    o.pose = attach({joint.pos, joint.yaw, out.type}, def.ports[entry]);
    Proposal p = propose(o, true);
    return p.connections && commit(p);
}
} // namespace play
