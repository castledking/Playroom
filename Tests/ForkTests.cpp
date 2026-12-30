#include "Sandbox.h"

#include <cstdlib>
#include <iostream>

namespace {
using namespace play;

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "ForkTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define EXPECT(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)

bool near(Vec3 a, Vec3 b) {
    return (a - b).length() < 1e-6;
}

void bendLoop(const std::string& key, double radius, int degrees) {
    const auto& bend = rails().at(key);
    const auto& exit = bend.ports.at(1);
    EXPECT(near(exit.pos, {radius * std::sin(rad(degrees)), radius * (1 - std::cos(rad(degrees)))}));
    EXPECT(exit.yaw == degrees && canFlipTrack(key) && hasRaisedVariant(key));
    EXPECT(std::abs(bend.paths.at(0).length - radius * rad(degrees)) < 1e-6);

    // Place the socket centres independently. Snapping the last curve must
    // close both seams even when mixing finishes at height.
    std::vector<Piece> loop;
    Graph graph;
    for (int yaw = 0; yaw < 360; yaw += degrees) {
        const Pose pose{Vec3{0, -radius, railRise}.rotated(yaw), double(yaw)};
        Piece piece{1 + yaw / degrees, loop.size() % 2 ? "gray." + key : key, pose};
        const auto snap = graph.snap(piece, 0);
        EXPECT(snap.valid && snap.connections == (yaw == 0 ? 0 : yaw + degrees == 360 ? 2 : 1));
        loop.push_back(piece);
        graph.build(loop);
    }
    EXPECT(graph.links().size() == loop.size());
    for (double sign : {-1., 1.}) {
        Cursor train{1, 0, 3, 1};
        EXPECT(graph.advance(train, sign * 3 * 2 * pi * radius));
        EXPECT(train.id == 1 && train.facing == 1 && std::abs(train.distance - 3) < 1e-6);
    }
}

void twoWayForks(const std::string& prefix, int side) {
    const std::string hand = side < 0 ? "left" : "right";
    const auto& compact = rails().at(prefix + "fork." + hand);
    EXPECT(near(compact.ports[1].pos, {20, 0}) && compact.ports[1].yaw == 0);
    EXPECT(near(compact.ports[2].pos, {20, side * 20.}) && compact.ports[2].yaw == side * 90);
    EXPECT(std::abs(compact.paths[1].length - 10 * pi) < 1e-6);

    // The parallel fork should mate with both platforms in a single placement.
    const auto& parallel = rails().at(prefix + "parallel." + hand);
    EXPECT(near(parallel.ports[1].pos, {40, 0}) && parallel.ports[1].yaw == 0);
    EXPECT(near(parallel.ports[2].pos, {40, side * 20.}) && parallel.ports[2].yaw == 0);
    for (int branch : {0, 1}) {
        Graph graph;
        graph.build({{1, compact.key, {}, branch}, {2, "short", {{-20, 0}, 0}}});
        Cursor approach{2, 0, 15, 1};
        EXPECT(graph.advance(approach, 10) && approach.id == 1 && approach.path == branch);

        const Piece station{2, "grand.station", {{40, side * 10.}, 0}};
        const Piece fork{1, parallel.key, {}, branch};
        graph.build({station});
        const auto fit = graph.snap(fork);
        EXPECT(fit.valid && fit.connections == 2 && near(fit.pose.pos, {}));
        graph.build({fork, station, {3, "short", {{-20, 0}, 0}}});
        Cursor train{3, 0, 15, 1};
        const double distance = parallel.paths[branch].length + 10;
        EXPECT(graph.advance(train, distance) && train.id == 2);
        EXPECT(train.path == (side < 0 ? 1 - branch : branch));
        EXPECT(graph.advance(train, -distance) && train.id == 3 && std::abs(train.distance - 15) < 1e-6);
    }
}

void stationTurn(const std::string& prefix) {
    // In the station layout the two 45-degree branches meet tip to tip.
    const Piece y{1, prefix + "fork.y", {}, 1};
    const Piece reverse{2, "left", {{50, 50}, -90}};
    const auto& arms = rails().at(y.key);
    const auto& left = rails().at(reverse.key);
    const Vec3 joint{10 + 20 * std::sqrt(2.), 40 - 20 * std::sqrt(2.)};
    EXPECT(near(arms.ports[1].pos, left.ports[2].pos));
    EXPECT(near(arms.ports[2].pos, joint) && near(reverse.pose.world(left.ports[2].pos), joint));
    Graph graph;
    graph.build({y});
    const auto fit = graph.snap(reverse, 0);
    EXPECT(fit.valid && fit.connections == 1);
    graph.build({y, reverse, {3, "short", {{-20, 0}, 0}}});
    Cursor train{3, 0, 15, 1};
    EXPECT(graph.advance(train, arms.paths[1].length + left.paths[1].length));
    EXPECT(train.id == 2 && train.path == 1 && train.facing == -1);
    EXPECT(near(graph.sample(train).pos, {50, 45}));
}

void automaticPierClearance() {
    Layout layout;
    layout.objects.emplace(1, Object{1, "bridge", {{270, 300, railRise}, 0}});
    layout.objects.emplace(2, Object{2, "long", {{271.5, 280, 0}, 90}});
    Sandbox game;
    EXPECT(game.load(encodeLayout(layout, layout.network())));
    auto pierCount = [&] {
        const auto parts = game.frame(1).parts;
        for (const auto& part : parts) {
            if (part.id == 1) {
                return std::count_if(part.shapes->begin(), part.shapes->end(), [](const Shape& s) {
                    return s.solid && s.center.z < -10;
                });
            }
        }
        return std::ptrdiff_t(-1);
    };
    EXPECT(pierCount() == 2);
    EXPECT(game.store(2) && pierCount() == 4);
    game.undo();
    EXPECT(pierCount() == 2);
}

void swapAtStation() {
    Layout layout;
    layout.objects.emplace(1, Object{1, "left", {{300, 300, railRise}, 0}});
    layout.objects.emplace(2, Object{2, "bridge", {{350, 310, railRise}, 90}});
    layout.objects.emplace(3, Object{3, "short", {{280, 300, railRise}, 0}});
    const auto bytes = encodeLayout(layout, layout.network());
    Sandbox game;
    EXPECT(game.load(bytes) && game.swapTurnout(1) && game.swapTurnout(2));
    EXPECT(game.layout().get(1)->key == "fork.y" && game.layout().get(2)->key == "left");
    EXPECT(game.network().links().size() == 2 && game.operate(1));
    Cursor train{3, 0, 15, 1};
    EXPECT(game.network().advance(train, 65) && train.id == 2 && train.path == 1);
    game.undo();
    game.undo();
    game.undo();
    EXPECT(game.save() == bytes);
}

void threeWayFork(const std::string& prefix) {
    const auto& y = rails().at(prefix + "fork.y");
    const auto& fork = rails().at(prefix + "fork.three");
    EXPECT(fork.switchPort == 0 && fork.ports.size() == 4 && fork.paths.size() == 3);
    EXPECT(near(fork.ports[1].pos, {40, 0}) && fork.ports[1].yaw == 0);
    EXPECT(std::abs(fork.paths[0].length - 40) < 1e-6);

    // Place a short line on the stem, the vacant centre socket and each original Y exit.
    const Pose origin{{250, 300, railRise}, 0};
    Layout layout;
    layout.objects.emplace(1, Object{1, fork.key, origin});
    layout.objects.emplace(2, Object{2, "short", {{230, 300, railRise}, 0}});
    for (int branch : {0, 1, 2}) {
        const auto& path = fork.paths[branch];
        EXPECT(path.from == 0 && path.to == branch + 1);
        const auto& port = branch ? y.ports[branch] : fork.ports[1];
        EXPECT(near(fork.ports[path.to].pos, port.pos) && fork.ports[path.to].yaw == port.yaw);
        const Id id = 3 + branch;
        layout.objects.emplace(id, Object{id, "short", {origin.world(port.pos), port.yaw}});
    }
    Sandbox game, restored;
    EXPECT(game.load(encodeLayout(layout, layout.network())));
    EXPECT(game.network().links().size() == 4 && !game.togglePoints(1, 1));
    for (int branch : {0, 1, 2}) {
        EXPECT(game.layout().objects.at(1).branch == branch);
        const auto bytes = game.save();
        EXPECT(restored.load(bytes) && restored.save() == bytes);
        const auto& graph = restored.network();
        Cursor train{2, 0, 15, 1};
        const double distance = fork.paths[branch].length + 10;
        EXPECT(graph.advance(train, distance) && train.id == 3 + branch);
        EXPECT(graph.advance(train, -distance) && train.id == 2 && std::abs(train.distance - 15) < 1e-6);
        // A trailing train may enter from any arm, regardless of the selected exit.
        for (int arm : {0, 1, 2}) {
            Cursor returning{3 + arm, 0, 5, -1};
            EXPECT(graph.advance(returning, 10) && returning.id == 1 && returning.path == arm);
            EXPECT(graph.advance(returning, fork.paths[arm].length) && returning.id == 2);
            EXPECT(returning.facing == -1 && std::abs(returning.distance - 15) < 1e-6);
        }
        EXPECT(game.operate(1));
        game.undo();
        EXPECT(game.save() == bytes);
        game.undo(true);
    }
    EXPECT(game.layout().objects.at(1).branch == 0);
    const auto before = game.save();
    layout.objects.at(1).branch = 3;
    EXPECT(!game.load(encodeLayout(layout, layout.network())) && game.save() == before);

    for (int arm : {0, 1}) {
        layout.objects.at(1) = Object{1, y.key, origin, arm};
        const auto original = encodeLayout(layout, layout.network());
        EXPECT(game.load(original) && game.network().links().size() == 3);
        EXPECT(game.swapTurnout(1) && game.network().links().size() == 4);
        const auto& upgraded = game.layout().objects.at(1);
        EXPECT(upgraded.key == fork.key && upgraded.branch == arm + 1);
        game.undo();
        EXPECT(game.save() == original);
    }
    layout.objects.at(1) = Object{1, fork.key, origin, 2};
    layout.objects.emplace(6, Object{6, "engine"});
    layout.objects.at(6).at = {1, 2, 20, 1};
    EXPECT(game.load(encodeLayout(layout, layout.network())));
    EXPECT(!game.operate(1) && game.layout().objects.at(1).branch == 2);
}

void threeWayControls(const std::string& prefix) {
    Sandbox game;
    game.press("tab");
    const std::string query = (prefix.empty() ? "" : "gray ") + std::string("three way");
    for (char c : query) {
        game.press(c == ' ' ? "space" : std::string(1, c));
    }
    game.press("enter");
    EXPECT(game.preview().object.key == prefix + "fork.three");
    game.press("escape");

    // Grand Central's Y faces the small crossing at the end of the centre path.
    const Pose origin{{300, 300, railRise}, -90};
    Layout layout;
    layout.objects.emplace(1, Object{1, prefix + "fork.y", origin});
    layout.objects.emplace(2, Object{2, "crossing.compact", {origin.world({40, 0}), origin.yaw}});
    EXPECT(game.load(encodeLayout(layout, layout.network())));
    game.enterBuildView({origin.world({6, 0, 45}), -90, -89, 65});
    EXPECT(game.focus().id == 1);
    game.press("rmb");
    game.press("3"); // Swap the existing Y without moving it
    EXPECT(game.layout().get(1)->key == prefix + "fork.three");
    EXPECT(game.network().links().size() == 1 && game.layout().get(1)->branch == 1);
    game.press("rmb");
    game.press("1"); // Route straight
    EXPECT(game.layout().get(1)->branch == 0);
    game.press("e");
    game.press("e");
    EXPECT(game.layout().get(1)->branch == 2);
    game.press("rmb");
    game.press("4"); // Build from the left, keep the train heading right
    EXPECT(game.extend());
    EXPECT(game.layout().get(3)->key == prefix + "short" && game.layout().get(1)->branch == 2);
    EXPECT(game.network().links().size() == 2);
}

void teePoints(const std::string& key) {
    Layout layout;
    layout.objects.emplace(1, Object{1, key, {{250, 300}, 0}});
    layout.objects.emplace(2, Object{2, "short", {{250, 300}, 180}});
    layout.objects.emplace(3, Object{3, "short", {{270, 280}, -90}});
    layout.objects.emplace(4, Object{4, "short", {{270, 320}, 90}});
    Sandbox game, restored;
    EXPECT(game.load(encodeLayout(layout, layout.network())));
    EXPECT(!game.togglePoints(1, -1) && !game.togglePoints(1, 3) && !game.togglePoints(2, 0));
    auto check = [](const Sandbox& session, int state) {
        EXPECT(session.layout().objects.at(1).branch == state);
        // The three short approaches point outwards from the junction.
        constexpr Id stem = 2, left = 3, right = 4;
        const Id exits[]{state & 1 ? right : left, state & 2 ? stem : right, state & 4 ? stem : left};
        for (int entry = 0; entry < 3; ++entry) {
            Cursor train{entry + 2, 0, 5, -1};
            const Id exit = exits[entry];
            const double run = train.id == stem || exit == stem ? 10 * pi : 40;
            EXPECT(session.network().advance(train, run + 10));
            EXPECT(train.id == exit && train.facing == 1 && std::abs(train.distance - 5) < 1e-6);
        }
    };
    check(game, 0);
    // Reach all eight settings, flipping just one entry per edit.
    int state = 0;
    for (int entry : {0, 1, 0, 2, 0, 1, 0}) {
        EXPECT(game.togglePoints(1, entry));
        const auto bytes = game.save();
        game.undo();
        check(game, state);
        game.undo(true);
        state ^= 1 << entry;
        check(game, state);
        EXPECT(restored.load(bytes) && restored.save() == bytes);
        check(restored, state);
    }
    // The through line is path 2, which had no equivalent on a two-way switch.
    layout.objects.emplace(5, Object{5, "engine"});
    layout.objects.at(5).at = {1, 2, 20, 1};
    EXPECT(game.load(encodeLayout(layout, layout.network())));
    EXPECT(!game.togglePoints(1, 0) && !game.togglePoints(1, 1) && !game.togglePoints(1, 2));
}
} // namespace

int main() {
    automaticPierClearance();
    swapAtStation();
    bendLoop("curve.tight.90", 20, 90);
    bendLoop("curve.90", 40, 90);
    bendLoop("curve.long.90", 60, 90);
    bendLoop("curve.long.45", 60, 45);
    for (const std::string prefix : {"", "gray."}) {
        twoWayForks(prefix, -1);
        twoWayForks(prefix, 1);
        stationTurn(prefix);
        threeWayFork(prefix);
        threeWayControls(prefix);
        teePoints(prefix + "fork.t");
    }
    std::cout << "Fork and curve tests passed\n";
}
