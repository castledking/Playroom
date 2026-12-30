#include "Sandbox.h"

namespace play {
namespace {
constexpr unsigned highlight = 0x13ffea;

bool vehiclesOnly(const Layout& layout, const std::set<Id>& ids) {
    return std::all_of(ids.begin(), ids.end(), [&](Id id) { return layout.get(id)->vehicle(); });
}

// Walk the couplings, not the creation IDs. With a selection, keep the
// picked train first and close the gaps left by cars that stayed behind.
std::vector<Id> trainOrder(const Layout& layout, Id pivot, const std::set<Id>& selection = {}) {
    std::map<Id, Id> next;
    for (const auto& [id, car] : layout.objects) {
        if (car.parent) {
            next[car.parent] = id;
        }
    }
    std::vector<Id> order;
    std::set<Id> seen;
    auto append = [&](Id id) {
        while (const Id parent = layout.get(id)->parent) {
            id = parent;
        }
        for (; id; id = next[id]) {
            if (selection.empty() || selection.contains(id)) {
                order.push_back(id);
                seen.insert(id);
            }
        }
    };
    append(pivot);
    for (Id id : selection) {
        if (!seen.contains(id)) {
            append(id);
        }
    }
    return order;
}

void stroke(Shapes& lines, Vec3 a, Vec3 b, double width, unsigned color = highlight) {
    const Vec3 d = b - a;
    lines.push_back({(a + b) * .5,
                     {d.length() + width * .25, width, width},
                     color,
                     deg(std::atan2(d.y, d.x)),
                     deg(std::atan2(d.z, std::hypot(d.x, d.y)))});
}

Shapes jointGuide(unsigned color) {
    Shapes lines;
    for (double side : {-1., 1.}) {
        // Point inward from outside the guardrails, leaving the connector itself visible.
        const Vec3 tip{0, side * (railWidth / 2 + 1), railTop + 1};
        for (double x : {-1.6, 1.6}) {
            stroke(lines, tip, tip + Vec3{x, side * 2, 0}, .55, color);
        }
        stroke(lines, tip, tip + Vec3{0, side * 4, 0}, .55, color);
    }
    return lines;
}

Shapes selectionOutline(const Object& o, const Shapes& model) {
    Shapes lines;
    if (o.rail()) {
        for (const auto& path : rails().at(o.key).paths) {
            const int steps = std::max(1, int(std::ceil(path.length / 3)));
            for (double side : {-1., 1.}) {
                Vec3 previous;
                for (int i = 0; i <= steps; ++i) {
                    const auto sample = path.sample(path.length * i / steps);
                    const Vec3 normal{-sample.tangent.y, sample.tangent.x, 0};
                    const Vec3 edge =
                        sample.pos + normal.unit() * (side * (railWidth / 2 - .34)) + Vec3{0, 0, bedTop + .58};
                    if (i) {
                        // A dark edge keeps the highlight distinct from the pale green running rails.
                        const Vec3 drop{0, 0, .23};
                        stroke(lines, previous - drop, edge - drop, .91, 0x06373c);
                        stroke(lines, previous, edge, .63);
                    }
                    previous = edge;
                }
            }
        }
        return lines;
    }
    // Outline the local corners, so adjacent totes and stacked trestles remain distinguishable.
    Vec3 lo{1e6, 1e6, 1e6}, hi{-1e6, -1e6, -1e6};
    for (const auto& s : model) {
        Vec3 h = s.size * .5;
        auto rotate = [](double& x, double& y, double angle) {
            const double c = std::abs(std::cos(rad(angle))), t = std::abs(std::sin(rad(angle)));
            const double first = c * x + t * y;
            y = t * x + c * y;
            x = first;
        };
        rotate(h.y, h.z, s.roll);
        rotate(h.x, h.z, s.pitch);
        rotate(h.x, h.y, s.yaw);
        lo = {std::min(lo.x, s.center.x - h.x), std::min(lo.y, s.center.y - h.y),
              std::min(lo.z, s.center.z - h.z)};
        hi = {std::max(hi.x, s.center.x + h.x), std::max(hi.y, s.center.y + h.y),
              std::max(hi.z, s.center.z + h.z)};
    }
    const Vec3 size = hi - lo;
    const double w = std::clamp(size.length() * .014, .43, 1.15);
    for (double x : {-1., 1.}) {
        for (double y : {-1., 1.}) {
            for (double z : {-1., 1.}) {
                const Vec3 corner{x < 0 ? lo.x - w : hi.x + w, y < 0 ? lo.y - w : hi.y + w,
                                  z < 0 ? lo.z + w : hi.z + w};
                stroke(lines, corner, corner - Vec3{x * size.x * .25, 0, 0}, w);
                stroke(lines, corner, corner - Vec3{0, y * size.y * .25, 0}, w);
                stroke(lines, corner, corner - Vec3{0, 0, z * size.z * .2}, w);
            }
        }
    }
    return lines;
}
} // namespace

void Sandbox::drawGuides(Frame& out) const {
    if (ghost.joint) {
        static const Shapes ready = jointGuide(highlight), blocked = jointGuide(0xff6540);
        out.parts.push_back({-3, *ghost.joint, ghost.valid ? &ready : &blocked, 0, true, true});
    }
    if (!moveSource.empty()) {
        return;
    }
    for (Id id : marked) {
        const Object& o = state.objects.at(id);
        const auto model = part(o);
        out.parts.push_back({-3, model.pose, &outlines.at(o.key), model.pitch, true, true});
        out.parts.back().roll = model.roll;
    }
}

void Sandbox::mark(Id id) {
    const auto& o = state.objects.at(id);
    if (!outlines.contains(o.key)) {
        outlines.emplace(o.key, selectionOutline(o, shapes(o)));
    }
    marked.insert(id);
    if (!pivot) {
        pivot = id;
    }
}

void Sandbox::clearMarks() {
    marked.clear();
    pivot = 0;
}

void Sandbox::toggleMark(Id id) {
    if (!state.get(id)) {
        return;
    }
    watch = 0;
    toastTime = 0;
    if (marked.empty() && state.get(pivot)) {
        mark(pivot);
    }
    if (marked.erase(id)) {
        if (pivot == id) {
            pivot = marked.empty() ? 0 : *marked.begin();
        }
        selected = pivot;
    } else {
        mark(id);
        selected = id;
    }
    if (const auto* item = state.get(selected); item && item->rail()) {
        lastTrack = selected;
        buildPath = 0;
    }
}

// Select a connected assembly, including its stacks of loose trestles.
// A lower track merely passing underneath does not join the assembly.
void Sandbox::selectLine(Id id) {
    const auto* hit = state.get(id);
    if (hit && hit->vehicle()) {
        watch = 0;
        toastTime = 0;
        clearMarks();
        for (Id car : trainOrder(state, id)) {
            mark(car);
        }
        pivot = selected = id;
        return;
    }
    if (!hit || !hit->rail()) {
        toggleMark(id);
        return;
    }
    auto line = graph.connected({id});
    std::vector<Vec3> joints;
    for (Id current : line) {
        const auto& rail = *state.get(current);
        const auto& def = rails().at(rail.key);
        for (const auto& port : def.ports) {
            joints.push_back(rail.pose.world(port.pos));
        }
        if (isBridge(rail.key)) {
            for (double x : bridgeBearings(rail.key, def.paths.front().length)) {
                joints.push_back(rail.pose.world({x, 0, -levelHeight(rail.key)}));
            }
        }
    }
    for (const auto& [key, o] : state.objects) {
        if (o.stored) {
            continue;
        }
        if (o.vehicle() && line.contains(o.at.id)) {
            line.insert(key);
        } else if (mountainBase(o.key) && std::any_of(joints.begin(), joints.end(), [&](Vec3 point) {
                       return (point - summitPose(o).pos).length() < .001;
                   })) {
            line.insert(key);
        } else if (o.strut() && std::any_of(joints.begin(), joints.end(), [&](Vec3 point) {
                       const Vec3 d = point - o.pose.pos;
                       return point.z >= metric::rise - .1 && d.z >= -.1 && std::hypot(d.x, d.y) < 1.5;
                   })) {
            line.insert(key);
        }
    }
    watch = 0;
    toastTime = 0;
    clearMarks();
    mark(id);
    for (Id other : line) {
        mark(other);
    }
    selected = lastTrack = id;
    buildPath = 0;
}

bool Sandbox::copySelection() {
    auto ids = marked;
    Id first = pivot;
    if (ids.empty()) {
        const Id aim = focus().id;
        first = state.get(first) ? first : (aim ? aim : selected);
        if (!state.get(first)) {
            notice("Select an object to copy");
            return false;
        }
        ids.insert(first);
    }
    const bool train = vehiclesOnly(state, ids);
    for (Id id : ids) {
        const auto& o = state.objects.at(id);
        if (catalogue.at(o.key).onePerLayout) {
            notice("One per layout   /   Deselect " + describe(catalogue.at(o.key)).name);
            return false;
        }
        if (o.vehicle() && !train && !ids.contains(o.at.id)) {
            notice("Select the track under each train too");
            return false;
        }
    }
    clipboard = snapshot(ids, first, false);
    notice("Copied " + std::to_string(ids.size()) + "   /   Ctrl + V  paste");
    return true;
}

std::vector<Proposal> Sandbox::snapshot(const std::set<Id>& ids, Id first, bool move) const {
    // A train's live pose comes from its rail. Use the rail as the anchor
    // when copying a train with the track beneath it.
    const bool train = vehiclesOnly(state, ids);
    if (!train && state.get(first)->vehicle()) {
        first = state.get(first)->at.id;
    }
    std::vector<Proposal> items;
    items.reserve(ids.size());
    auto add = [&](Id id, int seat = 0) {
        Proposal entry;
        entry.seatOffset = seat;
        entry.object = *state.get(id);
        auto& o = entry.object;
        if (o.vehicle()) {
            const auto model = part(o);
            o.pose = model.pose;
            entry.pitch = model.pitch;
            o.running = move && !train && o.running;
            if (!move || train) {
                o.speedBias = o.roll = 0;
            }
            // Only keep couplings that still lead to a copied locomotive.
            for (Id parent = o.parent; parent; parent = state.get(parent)->parent) {
                if (!ids.contains(parent)) {
                    o.parent = 0;
                    break;
                }
            }
        }
        items.push_back(entry);
    };
    add(first);
    if (train) {
        const auto order = trainOrder(state, first, ids);
        const int picked = int(std::find(order.begin(), order.end(), first) - order.begin());
        // Project successive seats outwards in both directions from the
        // grabbed car, including when the player grabbed a middle coach.
        for (int i = picked - 1; i >= 0; --i) {
            add(order[i], picked - i);
        }
        for (int i = picked + 1; i < int(order.size()); ++i) {
            add(order[i], picked - i);
        }
        return items;
    }
    for (Id id : ids) {
        if (id != first) {
            add(id);
        }
    }
    return items;
}

void Sandbox::beginMove() {
    if (marked.size() == 1) {
        const auto& o = *state.get(pivot);
        retrieve(o.key, o.id);
        return;
    }
    if (vehiclesOnly(state, marked)) {
        clearHand();
        moveSource = snapshot(marked, pivot, true);
        beginGroup();
        return;
    }
    for (const auto& [id, o] : state.objects) {
        if (o.stored || !o.vehicle()) {
            continue;
        }
        if (marked.contains(id) != marked.contains(o.at.id)) {
            notice("Select the train and its track together");
            return;
        }
    }
    clearHand();
    moveSource = snapshot(marked, pivot, true);
    remaining = state.network(marked);
    refreshStruts();
    beginGroup();
}

void Sandbox::beginPaste() {
    if (clipboard.empty()) {
        notice("Ctrl + C  copy a selection first");
        return;
    }
    if (state.next + clipboard.size() > 8193) {
        notice("Layout is full");
        return;
    }
    const auto& root = clipboard.front().object;
    if (clipboard.size() == 1 && (root.vehicle() || root.strut())) {
        // Loose vehicles and trestles keep their normal track and joint magnets.
        if (retrieve(root.key)) {
            ghost.object.speed = root.speed;
            spin = root.vehicle() ? (root.at.facing < 0 ? 180 : 0) : root.pose.yaw;
            project();
        }
        return;
    }
    clearHand();
    clearMarks();
    selected = 0;
    beginGroup();
}

void Sandbox::beginGroup() {
    const auto& source = moveSource.empty() ? clipboard : moveSource;
    const auto& root = source.front().object;
    watch = 0;
    toastTime = 0;
    paste.resize(source.size());
    ghost.object = root;
    ghost.object.id = 0;
    if (root.vehicle()) {
        spin = root.at.facing < 0 ? 180 : 0;
        project();
        return;
    }
    // Preserve the height of elevated track relative to its supporting surface.
    groupBase = root.pose.pos.z;
    for (const auto& entry : source) {
        const auto& o = entry.object;
        const double base = o.rail() || o.strut() ? shelfBelow(o.pose.pos) : o.pose.pos.z;
        groupBase = std::min(groupBase, base);
    }
    if (root.rail()) {
        // Only an exposed end of the pivot can mate with another line.
        for (const auto& port : rails().at(root.key).ports) {
            const auto end = root.pose.world(port.pos);
            const bool internal = std::any_of(source.begin() + 1, source.end(), [&](const Proposal& piece) {
                const auto& o = piece.object;
                if (!o.rail()) {
                    return false;
                }
                const auto& ports = rails().at(o.key).ports;
                return std::any_of(ports.begin(), ports.end(), [&](const Port& other) {
                    return (o.pose.world(other.pos) - end).length() < .001;
                });
            });
            if (!internal) {
                anchorPorts.push_back(port);
            }
        }
    }
    project();
}

void Sandbox::projectTrain(const std::vector<Proposal>& source, Vec3 target) {
    Object root = source.front().object;
    root.id = 0;
    root.pose = {target, spin};
    paste.front() = ghost = propose(root, false);
    Cursor ahead = ghost.object.at, behind = ahead;
    std::vector<Sample> seats;
    if (ghost.valid) {
        seats.push_back(graph.sample(ahead));
    }
    for (size_t i = 1; i < source.size(); ++i) {
        Object car = source[i].object;
        car.id = 0;
        const int offset = source[i].seatOffset;
        Cursor& seat = offset > 0 ? ahead : behind;
        if (seat.id && graph.advance(seat, offset > 0 ? couplingDistance : -couplingDistance)) {
            paste[i] = proposeVehicle(car, seat);
            const auto sample = graph.sample(seat);
            // On a short loop a train can catch its own tail.
            if (std::any_of(seats.begin(), seats.end(), [&](Sample at) { return trainConflict(at, sample); })) {
                paste[i].valid = false;
                paste[i].reason = "Train overlaps itself";
            }
            seats.push_back(sample);
        } else {
            seat = {};
            // Keep every car visible in the invalid preview off the rails.
            car.pose = ghost.object.pose;
            car.pose.pos = car.pose.world({offset * couplingDistance, 0, 0});
            paste[i] = {};
            paste[i].object = car;
            paste[i].reason = "Need more track · Q / R to flip";
        }
        if (ghost.valid && !paste[i].valid) {
            ghost.valid = false;
            ghost.reason = paste[i].reason;
        }
    }
}

void Sandbox::projectPaste(Vec3 target, std::optional<Pose> aligned) {
    const auto& source = moveSource.empty() ? clipboard : moveSource;
    const auto& root = source.front().object;
    if (root.vehicle()) {
        projectTrain(source, target);
        return;
    }
    Pose anchor{target + Vec3{0, 0, root.pose.pos.z - groupBase}, root.pose.yaw + spin};
    if (aligned) {
        anchor = *aligned;
    } else if (magnet && !anchorPorts.empty()) {
        anchor = placementGraph().snap({0, root.key, anchor, root.branch}, 13).pose;
    }
    // Snap only the pivot. Re-snapping each member can tear a loop apart.
    const double turn = anchor.yaw - root.pose.yaw;
    std::string reason;
    int connections = 0;
    for (size_t i = 0; i < source.size(); ++i) {
        auto& candidate = paste[i];
        candidate = source[i];
        Object& o = candidate.object;
        o.id = 0;
        o.pose.pos = anchor.pos + (o.pose.pos - root.pose.pos).rotated(turn);
        o.pose.yaw = std::remainder(o.pose.yaw + turn, 360.);
        if (!o.vehicle() && reason.empty()) {
            const auto p = propose(o, true);
            connections += p.connections;
            if (!p.valid) {
                reason = p.reason;
            }
        }
    }
    ghost = paste.front();
    ghost.connections = connections;
    ghost.valid = reason.empty();
    ghost.reason = reason;
}

bool Sandbox::commitPaste() {
    if (!ghost.valid) {
        notice(ghost.reason);
        return false;
    }
    if (!moveSource.empty()) {
        checkpoint();
        std::vector<Object> bases;
        for (size_t i = 0; i < paste.size(); ++i) {
            auto& o = state.objects.at(moveSource[i].object.id);
            if (!o.rail() && !o.vehicle() && !o.strut()) {
                bases.push_back(o);
            }
            if (ghost.object.vehicle()) {
                const Id id = o.id;
                o = paste[i].object;
                o.id = id;
            } else {
                o.pose = paste[i].object.pose;
            }
        }
        if (std::any_of(paste.begin(), paste.end(), [](const Proposal& p) { return p.object.vehicle(); })) {
            separateVehicles(marked);
        }
        selected = pivot;
        clearHand();
        for (const auto& base : bases) {
            settleAbove(base, marked);
        }
        rebuild();
        return true;
    }
    std::map<Id, Id> newIds;
    Id next = state.next;
    for (const auto& original : clipboard) {
        newIds.emplace(original.object.id, next++);
    }
    checkpoint();
    buildPath = 0;
    for (const auto& candidate : paste) {
        Object o = candidate.object;
        o.id = state.next++;
        if (o.vehicle()) {
            if (!ghost.object.vehicle()) {
                o.at.id = newIds.at(o.at.id);
            }
            if (o.parent) {
                o.parent = newIds.at(o.parent);
            }
        }
        if (o.rail()) {
            lastTrack = o.id;
        }
        state.objects.emplace(o.id, o);
        mark(o.id);
    }
    selected = pivot;
    clearHand();
    rebuild();
    return true;
}
} // namespace play
