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
            EXPECT(std::abs(track->pose.pos.z - (i == 2 ? railRise : 0.)) < 1e-6);
        }
    }
    const auto bytes = game.save();
    Sandbox restored;
    EXPECT(restored.load(bytes) && restored.save() == bytes);
    EXPECT(restored.network().links().size() == 2 * actions.size());
}

// Extending a ramp into the station must meet the upper track and leave both
// lower platforms on the floor. F again should follow that same route.
void extendIntoStation() {
    Room room = makeRoom();
    room.spawn = {150, 300, 0};
    room.spawnYaw = 0;
    Sandbox game(room);
    aim(game, {260, 300, 0});
    EXPECT(game.retrieve("incline") && game.place());
    const auto ramp = game.layout().objects.rbegin()->first;
    EXPECT(game.retrieve("grand.station") && game.extend());
    const auto& station = game.layout().objects.rbegin()->second;
    EXPECT(station.key == "grand.station" && std::abs(station.pose.pos.z) < 1e-6);
    EXPECT(game.extend() && game.network().links().size() == 2);
    Cursor train{ramp, 0, 0, 1};
    EXPECT(game.network().advance(train, rails().at("incline").paths.front().length + 5));
    EXPECT(train.id == station.id && train.path == 2);
    EXPECT(game.network().advance(train, longRun) && train.id == game.layout().objects.rbegin()->first);
    EXPECT(std::abs(game.network().sample(train).pos.z - railRise) < 1e-6);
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
    extendLandmark("grand.station", "grand central",
                   {"Build from platform 1", "Build from platform 2", "Build from upper track"});
    extendIntoStation();
    expressThroughSwitch("gray.left");
    expressThroughSwitch("gray.right");
    std::cout << "City railway and Grand Central tests passed\n";
}
