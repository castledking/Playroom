#include "Sandbox.h"
#include "TrackMesh.h"

#include <cstdlib>
#include <iostream>

namespace {
using namespace play;

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "CityRailTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define EXPECT(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)

void search(Sandbox& game, const std::string& text) {
    game.press("tab");
    for (char c : text) {
        game.press(c == ' ' ? "space" : std::string(1, c));
    }
}

void grayTracks() {
    Sandbox game;
    search(game, "gray");
    std::set<std::string> visible;
    for (const auto& ink : game.frame(16. / 9).hud) {
        if (ink.icon && ink.icon->category == "track") {
            visible.insert(ink.icon->key);
        }
    }
    game.press("escape");
    for (const std::string profile :
         {"half", "short", "long", "curve", "left", "right", "crossing", "crossing.compact", "stop"}) {
        const std::string key = "gray." + profile;
        EXPECT(visible.contains(key));
        const auto& base = rails().at(profile);
        const auto& gray = rails().at(key);
        EXPECT(base.ports.size() == gray.ports.size() && base.paths.size() == gray.paths.size());
        EXPECT(base.bufferLength == gray.bufferLength && base.switchPort == gray.switchPort);
        EXPECT(selectablePaths(key) == selectablePaths(profile) && canFlipTrack(key) == canFlipTrack(profile));
        for (size_t i = 0; i < base.ports.size(); ++i) {
            EXPECT((base.ports[i].pos - gray.ports[i].pos).length() < 1e-6);
            EXPECT(base.ports[i].yaw == gray.ports[i].yaw && base.ports[i].type == gray.ports[i].type);
        }
        // Changing plastic color must preserve the complete mould, including the switch lead and nibs.
        for (bool raised : {false, true}) {
            const auto regular = trackMesh(base, raised, 0), city = trackMesh(gray, raised, 0);
            EXPECT(regular.vertices.size() == city.vertices.size() && regular.indices == city.indices);
            bool tinted = false;
            for (size_t i = 0; i < regular.vertices.size(); ++i) {
                const auto& a = regular.vertices[i];
                const auto& b = city.vertices[i];
                EXPECT((a.position - b.position).length() < 1e-6);
                tinted |= a.color != b.color;
            }
            EXPECT(tinted);
        }
    }
}

void snapAndDrive(const std::string& key, int lines) {
    const auto& def = rails().at(key);
    EXPECT(int(def.paths.size()) == lines && int(def.ports.size()) == 2 * lines);
    const Pose base{{270, 260, 0}, 37};
    std::vector<Piece> assembly{{1, key, base}};
    Graph graph;
    graph.build(assembly);
    // Mix straight finishes at the two ends of each route, away from the room axes.
    for (int i = 0; i < 2 * lines; ++i) {
        const auto& port = def.ports[i];
        const Vec3 expected = base.world(port.pos);
        Piece track{i + 2, i % 2 ? "gray.short" : "short", {expected + Vec3{1, 1}, base.yaw + port.yaw + 3}};
        const auto joint = graph.snap(track);
        EXPECT(joint.valid && joint.connections == 1 && (joint.pose.pos - expected).length() < 1e-6);
        track.pose = joint.pose;
        assembly.push_back(track);
        graph.build(assembly);
    }
    EXPECT(graph.links().size() == def.ports.size());
    for (int i = 0; i < lines; ++i) {
        const auto& path = def.paths[i];
        Cursor train{path.from + 2, 0, 5, -1};
        EXPECT(graph.advance(train, 10) && train.id == 1 && train.path == i);
        EXPECT(graph.advance(train, path.length) && train.id == path.to + 2);
        EXPECT(graph.advance(train, -10) && train.id == 1 && train.path == i);
        EXPECT(graph.advance(train, -path.length) && train.id == path.from + 2);
        EXPECT(train.facing == -1 && std::abs(train.distance - 5) < 1e-6);
    }
    assembly.erase(assembly.begin());
    graph.build(assembly);
    const auto refit = graph.snap({1, key, {base.pos + Vec3{0, -2}, base.yaw}});
    EXPECT(refit.valid && refit.connections == 2 * lines);
}

void clearances(const std::string& key, double height) {
    Graph graph;
    graph.build({{1, key, {}}});
    EXPECT(!graph.snap({2, "gray.long", {{0, 10, height - .4}, 0}}, 0).valid);
    EXPECT(graph.snap({2, "gray.long", {{0, 10, height + .1}, 0}}, 0).valid);

    // Include decorative details. A train must clear the steps, lamps and
    // platform edges even though those parts don't block the player's feet.
    auto model = key == "city" ? cityCenterShapes() : grandStationShapes();
    for (auto& part : model) {
        part.solid = true;
    }
    for (const auto& path : rails().at(key).paths) {
        const auto mid = path.sample(path.length / 2);
        const Pose line{mid.pos, deg(std::atan2(mid.tangent.y, mid.tangent.x))};
        const Shapes corridor{{{0, 0, trainClearance / 2}, {path.length, 9.6, trainClearance}, 0}};
        EXPECT(!overlapsSolid(line, corridor, {}, model));
    }
}

void aim(Sandbox& game, Vec3 point) {
    const Camera eye = game.camera();
    const Vec3 d = point - eye.pos;
    game.look(deg(std::atan2(d.y, d.x)) - eye.yaw, deg(std::atan2(d.z, std::hypot(d.x, d.y))) - eye.pitch);
}

void contextAction(Sandbox& game, const std::string& label) {
    game.press("rmb");
    EXPECT(game.menuOpen());
    for (const auto& ink : game.frame(16. / 9).hud) {
        if (ink.text == label) {
            game.pointer((ink.x + ink.w / 2) / 1600, (ink.y + ink.h / 2) / 900, 16. / 9, true);
            break;
        }
    }
    EXPECT(!game.menuOpen());
}

void extendLandmark(const std::string& key, const std::string& query, const std::vector<std::string>& actions) {
    Room room = makeRoom();
    room.spawn = {150, 300, 0};
    room.spawnYaw = 0;
    Sandbox game(room);
    aim(game, {280, 300, 0});
    search(game, query);
    game.press("enter");
    EXPECT(game.preview().object.key == key && game.place());
    const auto& landmark = game.layout().objects.rbegin()->second;
    const auto& def = rails().at(key);
    for (size_t i = 0; i < actions.size(); ++i) {
        for (int end : {def.paths[i].to, def.paths[i].from}) {
            aim(game, landmark.pose.world({20, 0, 16}));
            EXPECT(game.focus().id == landmark.id);
            contextAction(game, actions[i]);
            const auto next = game.layout().next;
            game.press("f");
            const auto* track = game.layout().get(next);
            EXPECT(track && track->key == (key == "city" ? "gray.short" : "short"));
            EXPECT((track->pose.pos - landmark.pose.world(def.ports[end].pos)).length() < 1e-6);
            EXPECT(std::abs(track->pose.pos.z - (grandStation(key) ? levelHeight(key) : 0.)) < 1e-6);
        }
    }
    if (grandStation(key)) {
        const auto stationId = landmark.id;
        aim(game, landmark.pose.world({20, 0, 16}));
        contextAction(game, "Fit all 3 lower tracks");
        EXPECT(game.layout().get(stationId)->key == "metric.grand.hall");
        EXPECT(game.network().links().size() == 2 * actions.size());
        for (double y : {-halfRun, 0., halfRun}) {
            const auto rail = game.network().nearest(landmark.pose.world({20, y, 0}), .001);
            EXPECT(rail && game.layout().get(rail->id)->key == "long");
        }
        game.undo();
        EXPECT(game.layout().get(stationId)->key == key);
    }
    const auto bytes = game.save();
    Sandbox restored;
    EXPECT(restored.load(bytes) && restored.save() == bytes);
    EXPECT(restored.network().links().size() == 2 * actions.size());
}

// The ramp lines up with the upper deck even though the hall sits on the floor.
void extendIntoStation() {
    Room room = makeRoom();
    room.spawn = {150, 300, 0};
    room.spawnYaw = 0;
    Sandbox game(room);
    aim(game, {260, 300, 0});
    EXPECT(game.retrieve("incline") && game.place());
    const auto ramp = game.layout().objects.rbegin()->first;
    EXPECT(!game.retrieve("grand.station") && !game.retrieve("metric.grand.station"));
    EXPECT(game.retrieve("grand.hall") && game.extend());
    const auto& station = game.layout().objects.rbegin()->second;
    EXPECT(station.key == "grand.hall" && std::abs(station.pose.pos.z) < 1e-6);
    EXPECT(game.extend() && game.network().links().size() == 2);
    Cursor train{ramp, 0, 0, 1};
    EXPECT(game.network().advance(train, rails().at("incline").paths.front().length + 5));
    EXPECT(train.id == station.id && train.path == 0);
    EXPECT(game.network().advance(train, longRun) && train.id == game.layout().objects.rbegin()->first);
    EXPECT(std::abs(game.network().sample(train).pos.z - railRise) < 1e-6);
}

void independentPlatforms(const std::string& key) {
    Layout l;
    const Pose origin{{235, 300, 0}, 33};
    l.objects.emplace(1, Object{1, key, origin});
    l.objects.emplace(8192, Object{8192, key, origin, 0, true});
    const auto& def = rails().at(key);
    for (int i = 0; i < 3; ++i) {
        const auto& port = def.ports[def.paths[i].to];
        l.objects.emplace(2 + i, Object{2 + i, "short", {origin.world(port.pos), port.yaw + origin.yaw}});
        Object train{5 + i, "engine"};
        train.at = {1, i, 6, 1};
        l.objects.emplace(train.id, train);
    }
    const auto bytes = encodeLayout(l, l.network());
    Sandbox game;
    EXPECT(game.load(bytes));
    EXPECT(game.layout().get(1)->key == stationHall(key));
    EXPECT(game.layout().objects.at(8192).key == stationHall(key));
    EXPECT(game.layout().objects.at(8192).stored);
    EXPECT(game.layout().objects.size() == l.objects.size() + 2);
    EXPECT(game.network().links().size() == 3);
    for (int i = 0; i < 3; ++i) {
        auto at = game.layout().get(5 + i)->at;
        EXPECT(at.path == 0 && (i == 2 ? at.id == 1 : at.id != 1));
        EXPECT((game.network().sample(at).pos - origin.world(def.paths[i].sample(6).pos)).length() < 1e-6);
        EXPECT(game.network().advance(at, 40) && at.id == 2 + i);
    }
    const auto migrated = game.save();
    EXPECT(game.load(migrated) && game.save() == migrated);
    // Restore the same fixture without a high ID so new hand-laid pieces fit.
    l.objects.erase(8192);
    EXPECT(game.load(encodeLayout(l, l.network())));
    const auto split = game.save();
    EXPECT(game.fitPlatforms(1));
    game.undo();
    EXPECT(game.save() == split);
    EXPECT(game.fitPlatforms(1));
    const auto middle = game.network().nearest(origin.world({20, 0}), .001);
    EXPECT(middle && game.layout().get(middle->id)->key == "long");
    EXPECT(!game.fitPlatforms(1));
    EXPECT(game.store(middle->id) && !game.network().nearest(origin.world({20, 0}), .001));
    EXPECT(game.network().links().size() == 3);
    game.undo();
    const auto full = game.save();
    Sandbox copy;
    EXPECT(copy.load(full) && copy.save() == full);
    // An oncoming train in the centre bay should pass both outer trains.
    auto loaded = copy.layout();
    Object silver{50, "silver.engine"};
    silver.at = {middle->id, 0, 34, -1};
    loaded.objects.emplace(silver.id, silver);
    EXPECT(game.load(encodeLayout(loaded, loaded.network())));
    for (Id id : {5, 6, 50}) {
        EXPECT(game.operate(id));
    }
    for (int i = 0; i < 60; ++i) {
        game.tick(1. / 60);
    }
    for (Id id : {5, 6, 50}) {
        EXPECT(game.layout().get(id)->running);
    }
    EXPECT(std::abs(game.layout().get(50)->at.distance - 7.) < .001);
    auto model = grandStationShapes();
    for (auto& part : model) {
        part.solid = true;
    }
    for (double y : {-halfRun, 0., halfRun}) {
        const Shapes corridor{{{20, y, trainClearance / 2}, {40, 9.6, trainClearance}, 0}};
        EXPECT(!overlapsSolid({}, corridor, {}, model));
    }
}

// If even one of the two new rails would exceed the save limit, preserve the
// connected legacy station. No partial conversion or discarded objects.
void fullStationLayout() {
    Layout layout;
    layout.objects.emplace(1, Object{1, "grand.station", {{235, 300}, 0}});
    Object train{2, "engine"};
    train.at = {1, 1, 14, -1};
    layout.objects.emplace(2, train);
    for (int i = 3; i <= 8191; ++i) {
        layout.objects.emplace(i, Object{i, "half", {}, 0, true});
    }
    const auto bytes = encodeLayout(layout, layout.network());
    Sandbox game;
    EXPECT(game.load(bytes) && game.save() == bytes);
    EXPECT(game.network().valid(game.layout().get(2)->at));
    EXPECT(!game.retrieve("grand.station"));
}

void expressThroughSwitch(const std::string& key) {
    Layout layout;
    const Pose junction{{240, 300, 0}, 0};
    const Port& leg = rails().at(key).ports.at(2);
    layout.objects.emplace(1, Object{1, "city", {{200, 300, 0}, 0}});
    layout.objects.emplace(2, Object{2, key, junction});
    layout.objects.emplace(3, Object{3, "long", {{280, 300, 0}, 0}});
    layout.objects.emplace(4, Object{4, "gray.long", {junction.world(leg.pos), leg.yaw}});
    layout.objects.emplace(5, Object{5, "express"});
    layout.objects.emplace(6, Object{6, "coach"});
    layout.objects.at(5).at = {1, 0, 36, 1};
    layout.objects.at(6).at = {1, 0, 20, 1};
    Sandbox game;
    EXPECT(game.load(encodeLayout(layout, layout.network())));
    EXPECT(game.couple(6) && game.operate(2) && game.operate(5));
    for (int i = 0; i < 30; ++i) {
        game.tick(1. / 60);
    }
    const auto bytes = game.save();
    Sandbox resumed;
    EXPECT(resumed.load(bytes) && resumed.save() == bytes);
    const auto& motor = resumed.layout().objects.at(5);
    const auto& coach = resumed.layout().objects.at(6);
    EXPECT(motor.motor() && motor.running && motor.at.id == 2 && motor.at.path == 1);
    EXPECT(coach.carriage() && coach.parent == 5 && coach.at.id == 1);
    EXPECT(resumed.layout().objects.at(2).branch == 1 && !resumed.operate(2));
    for (int i = 0; i < 120; ++i) {
        resumed.tick(1. / 60);
    }
    EXPECT(motor.at.id == 4 && coach.at.id == 4);
    EXPECT(std::abs(motor.at.distance - coach.at.distance - 16) < 1e-6);
}
} // namespace

int main() {
    grayTracks();
    snapAndDrive("city", 2);
    snapAndDrive("grand.station", 3);
    clearances("city", 44.);
    clearances("grand.station", 31.2);
    extendLandmark("city", "city center", {"Build through the arch", "Build across the plaza"});
    extendLandmark("metric.grand.hall", "grand central", {"Build from upper track"});
    extendIntoStation();
    independentPlatforms("grand.station");
    independentPlatforms("metric.grand.station");
    fullStationLayout();
    expressThroughSwitch("gray.left");
    expressThroughSwitch("gray.right");
    std::cout << "City railway and Grand Central tests passed\n";
}
