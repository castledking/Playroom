#include "Rail.h"

#include <cstdlib>
#include <iostream>
#include <limits>

namespace {
using namespace play;

// Keep checks active in optimized and packaged test builds too.
void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "RailTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define EXPECT(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)
bool close(double a, double b, double tolerance = 1e-6) {
    return std::abs(a - b) < tolerance;
}
bool near(Vec3 a, Vec3 b, double tolerance = 1e-6) {
    return (a - b).length() < tolerance;
}

void definitions() {
    EXPECT(rails().size() >= 10);
    for (const auto& [key, def] : rails()) {
        EXPECT(key == def.key && !def.paths.empty());
        for (const Path& path : def.paths) {
            EXPECT(path.length > 0 && path.from >= 0);
            const Port& start = def.ports.at(path.from);
            const Sample first = path.sample(-1);
            EXPECT(near(first.pos, start.pos));
            EXPECT(near(first.tangent, Vec3{1, 0, 0}.rotated(start.yaw + 180)));
            if (path.to >= 0) {
                const Port& end = def.ports.at(path.to);
                const Sample last = path.sample(path.length + 1);
                EXPECT(near(last.pos, end.pos));
                EXPECT(near(last.tangent, Vec3{1, 0, 0}.rotated(end.yaw)));
            }
            // Non-uniform ramps and turnouts must cover equal distances at
            // constant speed. Arc length approximation error stays under 0.1 mm.
            Vec3 previous = first.pos;
            for (int i = 1; i <= 100; ++i) {
                const Sample point = path.sample(path.length * i / 100);
                EXPECT(close(point.tangent.length(), 1.));
                EXPECT(close((point.pos - previous).length(), path.length / 100, .01));
                previous = point.pos;
            }
        }
    }
}

void commonProfile() {
    const Path& curve = rails().at("curve").paths[0];
    const auto& hill = rails().at("hill.curve");
    const Pose deck{hill.ports[2].pos, hill.ports[2].yaw + 180};
    const double radius = rails().at("long").paths[0].length;
    EXPECT(close(radius, 40) && close(radius, 2 * rails().at("short").paths[0].length));
    EXPECT(close(curve.length, radius * rad(45)));
    for (int i = 0; i <= 32; ++i) {
        const double angle = rad(45) * i / 32;
        const auto flat = curve.sample(radius * angle);
        EXPECT(near(flat.pos, {radius * std::sin(angle), radius * (1 - std::cos(angle)), 0}));
        EXPECT(near(flat.tangent, {std::cos(angle), std::sin(angle), 0}));
        const auto upper = hill.paths[1].sample(radius * angle);
        EXPECT(near(upper.pos, deck.world(flat.pos)));
        EXPECT(near(upper.tangent, flat.tangent.rotated(deck.yaw)));
    }

    // Measure the height against the angle reached, since a climbing train
    // covers less horizontal distance per centimetre midway up a ramp.
    auto climb = [&](const char* key, double side, double sweep, double rise) {
        const Path& path = rails().at(key).paths[0];
        for (int i = 1; i < 64; ++i) {
            const auto s = path.sample(path.length * i / 64);
            const double angle = std::atan2(s.pos.x, radius - side * s.pos.y);
            const double t = angle / sweep;
            EXPECT(t > 0 && t < 1);
            EXPECT(near(s.pos, {radius * std::sin(angle), side * radius * (1 - std::cos(angle)),
                                rise * t * t * (3 - 2 * t)}));
            const Vec3 velocity{radius * sweep * std::cos(angle), side * radius * sweep * std::sin(angle),
                                rise * 6 * t * (1 - t)};
            EXPECT(near(s.tangent, velocity.unit()));
        }
    };
    climb("incline.left", -1, rad(90), railRise);
    climb("incline.right", 1, rad(90), railRise);
    climb("incline.mountain", 1, rad(180), mountainRise);
}

void mixedFigureEight() {
    // Build both lobes from fixed grid marks in a rotated frame. A discrepancy
    // in radius, phase or ramp run leaves an open end at the central crossing.
    const Pose frame{{211, 243, railRise}, 27};
    std::vector<Piece> parts;
    auto place = [&](const char* key, Vec3 p, double yaw) {
        parts.push_back({int(parts.size()) + 1, key, {frame.world(p), frame.yaw + yaw}});
    };
    auto bend = [&](Vec3 p, double yaw, int count) {
        const auto& end = rails().at("curve").ports[1];
        for (int i = 0; i < count; ++i) {
            place("curve", p, yaw);
            p = p + end.pos.rotated(yaw);
            yaw += end.yaw;
        }
    };
    // A rising quarter, reversed bridge, flat quarter and descending quarter.
    place("half", {10, 0}, 0);
    place("short", {20, 0}, 0);
    place("incline.right", {40, 0}, 0);
    place("bridge.blue", {80, 80, railRise}, -90);
    bend({80, 80, railRise}, 90, 2);
    place("incline.left", {0, 80}, 90);
    place("long", {0, 80}, -90);
    place("short", {0, 40}, -90);
    place("half", {0, 20}, -90);
    // The other lobe uses six ordinary curves, traversed backwards.
    place("half", {0, -10}, -90);
    place("short", {0, -20}, -90);
    bend({-40, 0}, 180, 6);
    place("short", {-40, 0}, 0);
    place("half", {-20, 0}, 0);

    const Id crossing = int(parts.size()) + 1;
    for (const std::string key : {"tower", "crossing.compact"}) {
        Graph graph;
        graph.build(parts);
        EXPECT(graph.links().size() == parts.size() - 2);
        const Pose origin{frame.world({-10, 0, key == "tower" ? -railRise : 0}), frame.yaw};
        const auto fit = graph.snap({crossing, key, {origin.pos + Vec3{1, 1}, origin.yaw + 3}});
        EXPECT(fit.valid && fit.connections == 4 && near(fit.pose.pos, origin.pos));
        parts.push_back({crossing, key, fit.pose});
        graph.build(parts);
        EXPECT(graph.links().size() == parts.size() + 1);
        double lap = 0;
        for (const Piece& piece : parts) {
            EXPECT(graph.snap(piece, 0).valid);
            for (const Path& path : rails().at(piece.key).paths) {
                if (piece.key == "tower" && path.from == 4) {
                    continue; // The separate top arch is not part of this figure eight.
                }
                lap += path.length;
            }
        }
        Cursor train{1, 0, 5, 1};
        const double toBridge = 5 + 20 + rails().at("incline.right").paths[0].length + 20;
        EXPECT(graph.advance(train, toBridge) && train.id == 4 && train.facing == -1);
        EXPECT(near(graph.sample(train).pos, frame.world({80, 60, railRise})));
        for (double advance : {lap - toBridge, -lap}) {
            EXPECT(graph.advance(train, advance));
            EXPECT(train.id == 1 && train.facing == 1 && close(train.distance, 5));
        }
        parts.pop_back();
    }
}

void loopAndEdits() {
    Graph graph;
    std::vector<Piece> pieces;
    const Pose start{{132, -34, 0}, 23};
    Pose next = start;
    const Port& end = rails().at("curve").ports[1];
    for (int i = 0; i < 8; ++i) {
        Piece piece{i + 1, "curve", next};
        if (i) {
            piece.pose.pos = next.pos + Vec3{.4, -1.8, 1};
            piece.pose.yaw = next.yaw + 19;
        }
        const Snap aligned = graph.snap(piece);
        EXPECT(aligned.valid && aligned.connections == (i == 7 ? 2 : (i == 0 ? 0 : 1)));
        EXPECT(near(aligned.pose.pos, next.pos));
        piece.pose = aligned.pose;
        pieces.push_back(piece);
        graph.build(pieces);
        next = {piece.pose.world(end.pos), piece.pose.yaw + end.yaw};
    }
    EXPECT(near(next.pos, start.pos));
    EXPECT(graph.links().size() == 8);
    EXPECT(graph.snap(pieces[3], 0).connections == 2); // dragging a piece can keep both links
    EXPECT(!graph.snap({99, "curve", pieces[3].pose}, 0).valid);
    const double lap = 8 * rails().at("curve").paths[0].length;
    Cursor train{1, 0, 7, 1};
    const Sample original = graph.sample(train);
    EXPECT(graph.advance(train, lap * 100000 + 6));
    EXPECT(train.id == 1 && close(train.distance, 13, .00001));
    EXPECT(graph.advance(train, -lap * 100000 - 6));
    EXPECT(near(graph.sample(train).pos, original.pos, .00001));
    EXPECT(near(graph.sample(train).tangent, original.tangent, .00001));
    for (int i = 0; i < 6000; ++i) {
        EXPECT(graph.advance(train, lap / 600));
    }
    EXPECT(near(graph.sample(train).pos, original.pos, .00001));
    // The same endpoints must be usable when building a curve backwards.
    const Piece removed = pieces[2];
    pieces.erase(pieces.begin() + 2);
    graph.build(pieces);
    EXPECT(graph.links().size() == 6);
    EXPECT(!graph.advance(train, lap));
    EXPECT(train.id == 2 && near(graph.sample(train).pos, removed.pose.pos));
    EXPECT(!graph.advance(train, -lap));
    EXPECT(train.id == 4 && close(train.distance, 0));
    EXPECT(graph.snap(removed).connections == 2);
    EXPECT(!graph.valid({3, 0, 0, 1}));
    EXPECT(!graph.advance(train, std::numeric_limits<double>::infinity()));
    EXPECT(!graph.valid({1, 0, -1, 1}) && !graph.valid({1, 0, 0, 0}) && !graph.valid({1, 1, 0, 1}));
}

void switchesAndCrossing() {
    for (const auto& key : {"left", "right"}) {
        Graph graph;
        const Port& diverge = rails().at(key).ports[2];
        std::vector<Piece> parts{{1, "short", {{-20, 0, 0}, 0}},
                                 {2, key, {}},
                                 {3, "long", {{40, 0, 0}, 0}},
                                 {4, "long", {diverge.pos, diverge.yaw}}};
        graph.build(parts);
        for (const auto& part : parts) {
            EXPECT(graph.snap(part, 0).valid);
        }
        EXPECT(graph.links().size() == 3);
        Cursor train{1, 0, 15, 1};
        EXPECT(graph.advance(train, 50) && train.id == 3 && close(train.distance, 5));
        parts[1].branch = 1;
        graph.build(parts);
        // Backing through a turnout from a trailing leg must still reach the trunk.
        EXPECT(graph.advance(train, -50) && train.id == 1 && close(train.distance, 15));
        EXPECT(graph.advance(train, 50) && train.id == 4);
        EXPECT(graph.advance(train, -50) && train.id == 1 && close(train.distance, 15));
        train = {1, 0, 10, -1};
        EXPECT(graph.advance(train, -57) && train.id == 4 && train.facing == -1);
    }

    Graph graph;
    const std::vector<Piece> arms = {{1, "short", {{-20, 0, 0}, 0}},
                                     {2, "short", {{40, 0, 0}, 0}},
                                     {3, "short", {{20, -40, 0}, 90}},
                                     {4, "short", {{20, 20, 0}, 90}}};
    graph.build(arms);
    const Snap crossing = graph.snap({5, "crossing", {{2, 1, 0}, -3}});
    EXPECT(crossing.valid && crossing.connections == 4);
    auto parts = arms;
    parts.push_back({5, "crossing", crossing.pose});
    graph.build(parts);
    EXPECT(graph.links().size() == 4);
    Cursor east{1, 0, 10, 1}, south{3, 0, 10, 1};
    EXPECT(graph.advance(east, 55) && east.id == 2);
    EXPECT(graph.advance(south, 55) && south.id == 4);
    EXPECT(graph.advance(south, -55) && south.id == 3);
    auto chosen = graph.nearest({20, -13, 1});
    EXPECT(chosen && chosen->id == 5 && chosen->path == 1 && close(chosen->distance, 7));
}

void turnoutGap() {
    const auto& half = rails().at("half").paths[0];
    const auto& curve = rails().at("curve");
    EXPECT(close(half.length, 10) && close(half.length * 2, rails().at("short").paths[0].length));
    for (const std::string key : {"left", "right"}) {
        // Build clockwise around the branch. A left switch is entered from its
        // trailing leg, so start building at its trunk and traverse it backwards.
        const bool right = key == "right";
        const auto& turnout = rails().at(key);
        const auto& branch = turnout.paths[1];
        EXPECT(close(branch.length, half.length + curve.paths[0].length));
        for (double distance : {0., 2., 5., 9., 10.}) {
            EXPECT(near(branch.sample(distance).pos, half.sample(distance).pos));
            EXPECT(near(branch.sample(distance).tangent, {1, 0, 0}));
        }
        auto mirror = [&](Vec3 p) { return Vec3{p.x, right ? p.y : -p.y, p.z}; };
        for (int i = 0; i <= 16; ++i) {
            const double d = curve.paths[0].length * i / 16;
            const auto arc = curve.paths[0].sample(d);
            const auto turn = branch.sample(half.length + d);
            EXPECT(near(turn.pos, Vec3{half.length, 0, 0} + mirror(arc.pos)));
            EXPECT(near(turn.tangent, mirror(arc.tangent)));
        }

        // Placing a train on the common lead should follow the points.
        // After the fork the closest rail wins, even on the inactive route.
        Graph selection;
        for (int selected : {0, 1}) {
            selection.build({{1, key, {}, selected}});
            auto at = selection.nearest({5, 0, 1.5});
            EXPECT(at && at->path == selected && close(at->distance, 5));
            EXPECT(selection.advance(*at, 22));
            EXPECT(near(selection.sample(*at).pos, turnout.paths[selected].sample(27).pos));
            for (int route : {0, 1}) {
                const auto chosen = selection.nearest(turnout.paths[route].sample(27).pos, .01);
                EXPECT(chosen && chosen->path == route && close(chosen->distance, 27, .001));
            }
        }
        const auto& start = turnout.ports[right ? 2 : 0];
        Pose next{start.pos, start.yaw}, gap{};
        std::vector<Piece> parts{{1, key, {}, 1}};
        for (int i = 0; i < 7; ++i) {
            if (i == (right ? 3 : 4)) {
                gap = next;
                next.pos = gap.world(rails().at("half").ports[1].pos);
            }
            parts.push_back({i + 2, "curve", next});
            const Pose& placed = parts.back().pose;
            next = {placed.world(curve.ports[1].pos), placed.yaw + curve.ports[1].yaw};
        }
        Graph graph;
        graph.build(parts);
        if (graph.links().size() != 7) {
            std::cerr << key << " turnout, expected 7 links before filling the gap, got " << graph.links().size() << '\n';
            for (const Piece& p : parts) {
                std::cerr << p.id << " at " << p.pose.pos.x << ", " << p.pose.pos.y << ", " << p.pose.pos.z
                          << " yaw " << p.pose.yaw << '\n';
            }
        }
        EXPECT(graph.links().size() == 7);
        EXPECT(!graph.snap({9, "short", gap}, 0).valid);
        const auto fit = graph.snap({9, "half", {gap.pos + Vec3{1, -2, 0}, gap.yaw + 8}});
        EXPECT(fit.valid && fit.connections == 2 && near(fit.pose.pos, gap.pos));
        parts.push_back({9, "half", fit.pose});
        graph.build(parts);
        EXPECT(graph.links().size() == 9);
        const double lap = turnout.paths[1].length + 7 * curve.paths[0].length + half.length;
        Cursor train{9, 0, 5, 1};
        for (double distance : {lap, -lap}) {
            EXPECT(graph.advance(train, distance));
            EXPECT(train.id == 9 && train.facing == 1 && close(train.distance, 5));
        }
    }
}

void clockTower() {
    const auto& def = rails().at("tower");
    EXPECT(def.ports.size() == 6 && def.paths.size() == 3 && def.switchPort == -1);
    Graph graph;
    std::vector<Piece> parts{{1, "short", {{10, -30, railRise}, 90}}, {2, "short", {{10, 10, railRise}, 90}},
                             {3, "short", {{-20, 0, railRise}, 0}},   {4, "short", {{20, 0, railRise}, 0}},
                             {5, "short", {{10, -30, towerTop}, 90}}, {6, "short", {{10, 10, towerTop}, 90}}};
    graph.build(parts);
    const auto fit = graph.snap({7, "tower", {{1, 2, 0}, 7}});
    EXPECT(fit.valid && fit.connections == 6 && near(fit.pose.pos, {}));
    parts.push_back({7, "tower", fit.pose});
    graph.build(parts);
    EXPECT(graph.links().size() == 6);
    EXPECT(!graph.nearest({10, 0, 0}, 1)); // The ground-floor arch has no integral track.
    for (int route = 0; route < 3; ++route) {
        const Path& path = def.paths[route];
        EXPECT(path.from == route * 2 && path.to == route * 2 + 1);
        EXPECT(path.traffic == Traffic::Both && close(path.length, 20));
        const Vec3 centre{10, 0, route == 2 ? 2 * railRise : railRise};
        const Vec3 axis = route == 1 ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
        const auto chosen = graph.nearest(centre + axis * 6, 1);
        EXPECT(chosen && chosen->id == 7 && chosen->path == route);
        Cursor train{path.from + 1, 0, 10, 1};
        EXPECT(graph.advance(train, 20) && train.id == 7 && train.path == route);
        EXPECT(near(graph.sample(train).pos, centre) && near(graph.sample(train).tangent, axis));
        EXPECT(graph.advance(train, 20) && train.id == path.to + 1 && close(train.distance, 10));
        EXPECT(graph.advance(train, -40) && train.id == path.from + 1 && close(train.distance, 10));
    }

    EXPECT(close(towerHeight, 52.4));
    EXPECT(!graph.snap({8, "short", {{0, 0, towerHeight - .1}, 0}}, 0).valid);
    EXPECT(graph.snap({8, "short", {{0, 0, towerHeight + .1}, 0}}, 0).valid);
}

void towerUnderpass() {
    Graph graph;
    const Piece tower{1, "tower", {}};
    EXPECT(graph.snap(tower, 0).valid);
    EXPECT(!graph.snap({1, "tower", {{0, 0, railRise}, 0}}, 0).valid);

    // Either placement order must work without connecting the floor to the upper diamond.
    auto overlay = [&](const Piece& track, bool fits) {
        graph.build({track});
        const auto over = graph.snap(tower, 0);
        EXPECT(over.valid == fits && over.connections == 0);
        graph.build({tower});
        const auto under = graph.snap(track, 0);
        EXPECT(under.valid == fits && under.connections == 0);
    };
    overlay({2, "long", {{-6.25, 0, 0}, 0}}, true);
    overlay({2, "half", {{3.8, 0, 0}, 0}}, true);
    overlay({2, "long", {{10, -20, 0}, 90}}, false); // sideways through both walls
    overlay({2, "long", {{-10, 3, 0}, 0}}, false);   // shifted into a pier
    const auto& bend = rails().at("curve").paths[0];
    const auto mid = bend.sample(bend.length / 2);
    overlay({2, "curve", {Vec3{10, 0, 0} - mid.pos.rotated(-22.5), -22.5}}, true);
    for (double side : {-1., 1.}) {
        overlay({2, "short", {{0, side * 13.9, 0}, 0}}, false);
        overlay({2, "short", {{0, side * 14, 0}, 0}}, true);
    }

    // A joint can land anywhere beneath a rotated tower, with no change in the floor route.
    const Pose base{{180, 265, 0}, 36};
    const Piece rotated{1, "tower", base};
    for (double seam : {2.4, 10., 17.6}) {
        const Piece a{2, "short", {base.world({seam - 20, 0, 0}), base.yaw}};
        const Piece b{3, "short", {base.world({seam, 0, 0}), base.yaw}};
        graph.build({a, b});
        const auto over = graph.snap(rotated, 0);
        EXPECT(over.valid && over.connections == 0);
        graph.build({rotated, a});
        const auto under = graph.snap(b, 0);
        EXPECT(under.valid && under.connections == 1);
        graph.build({rotated, a, b});
        EXPECT(graph.links().size() == 1);
        Cursor train{2, 0, 10, 1};
        EXPECT(graph.advance(train, 20) && train.id == 3 && close(train.distance, 10));
        EXPECT(graph.advance(train, -20) && train.id == 2 && close(train.distance, 10));
    }
}

void stackedRoutes(const std::string& key) {
    const auto& def = rails().at(key);
    EXPECT(def.ports.size() == 4 && def.paths.size() == 2);
    const bool curved = key == "hill.curve";
    const double deck = def.paths[1].length;
    EXPECT(close(deck, curved ? rails().at("curve").paths[0].length : 20));
    EXPECT(close(def.ports[2].yaw, curved ? -112.5 : -90));
    EXPECT(close(def.ports[3].yaw, curved ? 112.5 : 90));
    auto approach = [&](int socket) {
        const auto& port = def.ports[socket];
        const double heading = port.yaw + 180;
        return Pose{port.pos - Vec3{40, 0, railRise}.rotated(heading), heading};
    };
    Graph graph;
    std::vector<Piece> arms{{1, "short", {{-20, 0, 0}, 0}},
                            {2, "short", {{20, 0, 0}, 0}},
                            {3, "incline", approach(2)},
                            {4, "incline", approach(3)}};
    graph.build(arms);
    const auto fit = graph.snap({5, key, {{1, 2, 0}, 7}});
    EXPECT(fit.valid && fit.connections == 4 && near(fit.pose.pos, {}));
    arms.push_back({5, key, fit.pose});
    graph.build(arms);
    EXPECT(graph.links().size() == 4);
    for (const auto& part : arms) {
        EXPECT(graph.snap(part, 0).valid);
    }

    const double ramp = rails().at("incline").paths[0].length;
    Cursor lower{1, 0, 10, 1}, upper{3, 0, 0, 1};
    EXPECT(graph.advance(lower, 20) && graph.advance(upper, ramp + deck / 2));
    EXPECT(lower.id == 5 && lower.path == 0 && near(graph.sample(lower).pos, {10, 0, 0}));
    EXPECT(upper.id == 5 && upper.path == 1 && near(graph.sample(upper).pos, {10, 0, railRise}));
    const auto floor = graph.nearest({10, 0, 1}), raised = graph.nearest({10, 0, railRise + 1});
    EXPECT(floor && floor->id == 5 && floor->path == 0);
    EXPECT(raised && raised->id == 5 && raised->path == 1);
    EXPECT(graph.advance(lower, 20) && lower.id == 2 && close(lower.distance, 10));
    EXPECT(graph.advance(upper, (deck + ramp) / 2) && upper.id == 4 && upper.facing == -1);
    EXPECT(close(graph.sample(upper).pos.z, railRise / 2) && graph.sample(upper).tangent.z < 0);
    EXPECT(graph.advance(lower, -40) && lower.id == 1 && close(lower.distance, 10));
    EXPECT(graph.advance(upper, -ramp - deck) && upper.id == 3 && close(upper.distance, ramp / 2));
    EXPECT(graph.snap({6, "short", {{0, 0, 3 * railRise}, 0}}, 0).valid);
    EXPECT(graph.snap({6, "short", {{0, 0, 5 * railRise}, 0}}, 0).valid);
}

void climbingTurns() {
    for (double side : {-1., 1.}) {
        const auto key = side < 0 ? "incline.left" : "incline.right";
        const double ramp = rails().at(key).paths[0].length;
        Graph graph;
        std::vector<Piece> parts{{1, "short", {{-20, 0, 0}, 0}},
                                 {3, "bridge", {{40, side * 40, railRise}, side * 90}}};
        graph.build(parts);
        const auto fit = graph.snap({2, key, {{1, 1, 0}, 3}});
        EXPECT(fit.valid && fit.connections == 2);
        parts.push_back({2, key, fit.pose});
        graph.build(parts);
        Cursor train{1, 0, 10, 1};
        EXPECT(graph.advance(train, 10 + ramp / 2) && train.id == 2);
        EXPECT(close(graph.sample(train).pos.z, railRise / 2) && graph.sample(train).tangent.z > 0);
        EXPECT(graph.advance(train, ramp / 2 + 10) && train.id == 3);
        EXPECT(near(graph.sample(train).pos, {40, side * 50, railRise}));
        EXPECT(graph.advance(train, -ramp - 20) && train.id == 1 && close(train.distance, 10));
    }
}

void mountainTerminal() {
    // Bare summit props leave the deck free for a stop or a through line.
    EXPECT(!rails().count("mountain.peak") && !rails().count("mountain.loaded"));
    EXPECT(!rails().count("mountain.base") && !rails().count("alpine.lodge"));
    const auto& old = rails().at("alpine.summit").paths.front();
    EXPECT(close(mountainFoot("alpine.summit"), metric::rise));
    EXPECT(near(old.sample(old.length).pos, {45.72, 0, 25.8}));
    const auto& ramp = rails().at("alpine.ridge").paths.front();
    EXPECT(close(mountainFoot("alpine.ridge"), metric::rise));
    EXPECT(near(ramp.sample(0).tangent, {1, 0, 0}));
    EXPECT(near(ramp.sample(ramp.length).pos, {61.72, 0, 25.8}));
    EXPECT(near(ramp.sample(ramp.length).tangent, {1, 0, 0}));
    for (int i = 0; i <= 100; ++i) {
        const auto t = ramp.sample(ramp.length * i / 100.).tangent;
        EXPECT(t.x > 0 && t.z >= -1e-6 && t.z / t.x < .53);
    }
    const auto& direct = rails().at("mountain.ramp").paths.front();
    EXPECT(near(direct.sample(direct.length).pos, {45.72, 0, mountainRise}));
    EXPECT(rails().at("mountain.buffer").ports.at(0).type == "standard");
    EXPECT(rails().at("mountain.stop").ports.at(0).type == "standard");
    Graph graph;
    const Piece approach{1, "short", {{-20, 0, 0}, 0}}, ascent{2, "incline.mountain", {}};
    graph.build({approach, ascent});
    EXPECT(graph.links().size() == 1);
    const auto fit = graph.snap({3, "mountain", {{1, 79, 0}, 178}});
    EXPECT(fit.valid && fit.connections == 1 && near(fit.pose.pos, {0, 80, 0}));
    const Piece legacy{3, "mountain", fit.pose};
    const Pose deck{{0, 80, mountainRise}, 180};
    const Piece separate{3, "mountain.stop", deck}, through{4, "short", deck};
    EXPECT(graph.snap(through, 0).valid && graph.snap(separate, 0).valid);
    graph.build({{4, "short", {{20, 80, mountainRise}, 180}}});
    EXPECT(graph.snap(legacy, 0).valid);
    const double climb = rails().at(ascent.key).paths[0].length;
    graph.build({approach, ascent, through, {5, "short", {{-20, 80, mountainRise}, 180}}});
    Cursor running{2, 0, climb - 5, 1};
    EXPECT(graph.advance(running, 30) && running.id == 5 && close(running.distance, 5));
    // Old integrated mountains and new add-on stops end at the same point.
    for (const auto& summit : {legacy, separate}) {
        graph.build({approach, ascent, summit});
        EXPECT(graph.links().size() == 2);
        Cursor train{1, 0, 10, 1};
        EXPECT(graph.advance(train, 10 + climb / 2) && train.id == 2);
        EXPECT(close(graph.sample(train).pos.z, mountainRise / 2));
        EXPECT(!graph.advance(train, climb / 2 + 30) && train.id == 3);
        EXPECT(near(graph.sample(train).pos, {-24, 80, 3 * railRise}));
        EXPECT(graph.advance(train, -24 - climb - 10) && train.id == 1 && close(train.distance, 10));
    }
}

void suspensionBridges() {
    const double ramp = rails().at("incline").paths[0].length;
    for (const auto& key : {"bridge.red", "bridge.blue"}) {
        // Fill the gaps on both sides of a stock bridge with the new spans.
        EXPECT(rails().count(key) && close(rails().at(key).paths[0].length, 40));
        Graph graph;
        std::vector<Piece> spans{
            {1, "incline", {}}, {3, "bridge", {{80, 0, railRise}, 0}}, {5, "incline", {{200, 0, 0}, 180}}};
        graph.build(spans);
        for (int id : {2, 4}) {
            const double x = (id - 1) * 40.;
            const auto fit = graph.snap({id, key, {{x + 1, -1, railRise - 2}, 4}});
            EXPECT(fit.valid && fit.connections == 2 && near(fit.pose.pos, {x, 0, railRise}));
            spans.push_back({id, key, fit.pose});
            graph.build(spans);
        }
        EXPECT(graph.links().size() == 4);
        Cursor train{1, 0, ramp / 2, 1};
        EXPECT(graph.advance(train, ramp + 120) && train.id == 5 && close(train.distance, ramp / 2));
        EXPECT(graph.advance(train, -ramp - 120) && train.id == 1 && close(train.distance, ramp / 2));
    }
}

void gradesAndBuffers() {
    Graph graph;
    std::vector<Piece> parts{{1, "incline", {}}};
    graph.build(parts);
    const auto bridge = graph.snap({2, "bridge", {{39, -2, 10}, 4}});
    EXPECT(bridge.valid && bridge.connections == 1 && near(bridge.pose.pos, {40, 0, railRise}));
    parts.push_back({2, "bridge", bridge.pose});
    graph.build(parts);
    const auto down = graph.snap({3, "incline", {{120, 1, 0}, 178}});
    EXPECT(down.valid && down.connections == 1 && near(down.pose.pos, {120, 0, 0}));
    parts.push_back({3, "incline", down.pose});
    parts.push_back({4, "stop", {{120, 0, 0}, 0}});
    graph.build(parts);
    EXPECT(graph.links().size() == 3);
    for (const auto& part : parts) {
        EXPECT(graph.snap(part, 0).valid);
    }
    const double run = rails().at("incline").paths[0].length;
    Cursor train{1, 0, 0, 1};
    EXPECT(graph.advance(train, run * 1.5 + 40));
    EXPECT(train.id == 3 && train.facing == -1 && close(graph.sample(train).pos.z, railRise / 2));
    EXPECT(graph.sample(train).tangent.z < 0 && graph.sample(train).tangent.x > 0);
    const auto chosen = graph.nearest(graph.sample(train).pos, .1);
    EXPECT(chosen && chosen->id == 3 && close(chosen->distance, run / 2));
    EXPECT(!graph.advance(train, 100) && train.id == 4 && close(train.distance, 12));
    EXPECT(!graph.advance(train, -200) && train.id == 1 && close(train.distance, 0));
    EXPECT(!graph.snap({5, "short", {{136, 0, 0}, 0}}, 0).valid); // reserved buffer
    EXPECT(graph.snap({5, "long", {{60, -20, 0}, 90}}, 0).valid); // underpass
    EXPECT(!graph.snap({5, "long", {{60, -20, 6}, 90}}, 0).valid);
    EXPECT(!graph.snap({5, "long", {{60, -20, 12}, 90}}, 0).valid);
    EXPECT(!graph.snap({5, "long", {{10, -20, 0}, 90}}, 0).valid); // insufficient ramp clearance
    EXPECT(!graph.snap({5, "long", {{120, 0, -1}, 90}}, 0).valid);
    EXPECT(!graph.nearest({60, 0, 0}, 5));
    EXPECT(!graph.snap({5, "unknown", {}}, 0).valid);
}

void loadAndScale() {
    Graph graph;
    std::vector<Piece> parts;
    for (int i = 0; i < 500; ++i) {
        parts.push_back({i + 1, "short", {{i * 20., 0, 0}, 0}});
    }
    std::reverse(parts.begin(), parts.end());
    graph.build(parts);
    EXPECT(graph.links().size() == 499);
    for (const Link& edge : graph.links()) {
        EXPECT(edge.a + 1 == edge.b && edge.portA == 1 && edge.portB == 0);
    }
    EXPECT(!graph.snap({1001, "long", {{2500, -10, 0}, 90}}, 0).valid);
    EXPECT(graph.snap({1001, "long", {{2500, 8, 0}, 0}}, 0).valid);
    Cursor train{1, 0, 0, 1};
    EXPECT(graph.advance(train, 9999) && train.id == 500 && close(train.distance, 19));
    EXPECT(!graph.advance(train, -10001) && train.id == 1 && close(train.distance, 0));
    graph.build({{1, "short", {}}, {2, "short", {{20, 0, 3}, 0}}, {3, "short", {{20, 0, 0}, 45}}});
    EXPECT(graph.links().empty()); // same XY is insufficient, and headings must oppose
}

void registration() {
    for (const auto& [key, def] : rails()) {
        EXPECT(registerRail(def));
    }
    const size_t stock = rails().size();
    Graph live;
    live.build({{1, "short", {}}});
    RailDef custom{"addons.siding",
                   {{{}, 180}, {{15, 0, 0}, 0}},
                   {{0, 1, {}, {5, 0, 0}, {10, 0, 0}, {15, 0, 0}, Traffic::ToFrom}}};
    EXPECT(registerRail(custom));
    EXPECT(registerRail(custom));
    EXPECT(rails().size() == stock + 1);
    EXPECT(near(live.sample({1, 0, 7, 1}).pos, {7, 0, 0}));
    auto conflict = custom;
    conflict.paths[0].traffic = Traffic::Both;
    EXPECT(!registerRail(conflict));
    live.build({{1, "short", {}}, {2, custom.key, {{20, 0, 0}, 0}}});
    auto train = live.nearest({30, 0, 0});
    EXPECT(train && train->id == 2 && train->facing == -1);
    EXPECT(live.advance(*train, 15) && train->id == 1 && close(train->distance, 15));
    EXPECT(!live.advance(*train, -10) && train->id == 1 && close(train->distance, 20));

    auto bad = custom;
    bad.key = "addons.bad";
    bad.ports[1].yaw = 15;
    EXPECT(!registerRail(bad));
    bad.ports[1].yaw = 0;
    bad.ports[0].pos.z = std::numeric_limits<double>::quiet_NaN();
    EXPECT(!registerRail(bad));
    bad.ports[0].pos.z = 0;
    bad.paths[0].from = 3;
    EXPECT(!registerRail(bad));
    bad.paths[0].from = 0;
    bad.switchPort = 0;
    EXPECT(!registerRail(bad));
    bad.switchPort = -1;
    bad.paths.emplace_back(0, 1, Vec3{}, Vec3{}, Vec3{}, Vec3{});
    EXPECT(!registerRail(bad));
    EXPECT(!rails().count(bad.key));

    custom.key = "addons.narrow";
    custom.ports[0].type = "narrow";
    EXPECT(registerRail(custom));
    live.build({{1, "short", {}}});
    EXPECT(!live.snap({3, custom.key, {{20, 0, 0}, 0}}, 0).valid);
    live.build({{1, "short", {}}, {3, custom.key, {{20, 0, 0}, 0}}});
    EXPECT(live.links().empty());
}
} // namespace

int main() {
    definitions();
    commonProfile();
    mixedFigureEight();
    loopAndEdits();
    switchesAndCrossing();
    turnoutGap();
    clockTower();
    towerUnderpass();
    stackedRoutes("hill.straight");
    stackedRoutes("hill.curve");
    climbingTurns();
    mountainTerminal();
    suspensionBridges();
    gradesAndBuffers();
    loadAndScale();
    registration();
    std::cout << "Railway tests passed\n";
}
