#include "Sandbox.h"

#include <cstdlib>
#include <iostream>

namespace {
using namespace play;

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "TowerSaveTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define EXPECT(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)

// Recreate the v1 socket table independently of the current tower definition.
// A v1 save has the same binary fields as current saves with different rail identities.
void installLegacyFixture() {
    RailDef def{"fixture.tower", {}, {}};
    auto line = [&](Vec3 start, Vec3 end, double yaw) {
        const int from = static_cast<int>(def.ports.size());
        const Vec3 handle = (end - start) * (1. / 3);
        def.ports.push_back({start, yaw + 180});
        def.ports.push_back({end, yaw});
        def.paths.emplace_back(from, from + 1, start, start + handle, end - handle, end);
    };
    line({}, {20, 0, 0}, 0);
    line({10, -10, 12}, {10, 10, 12}, 90);
    line({0, 0, 12}, {20, 0, 12}, 0);
    EXPECT(registerRail(std::move(def)));
}

std::vector<uint8_t> legacyBytes(const Layout& original) {
    auto fixture = original;
    fixture.objects.at(1).key = "fixture.tower";
    auto bytes = encodeLayout(original, fixture.network());
    bytes[4] = 1;
    return bytes;
}

Layout legacyTower(int path, double elevation) {
    Layout layout;
    const Pose pose{{180, 240, elevation}, 35};
    layout.objects.emplace(1, Object{1, "tower", pose});
    const auto& def = rails().at("fixture.tower");
    for (int i = 0; i < 6; ++i) {
        const auto& port = def.ports[i];
        const double yaw = pose.yaw + port.yaw + (i % 2 ? 0 : 180);
        const Vec3 start = pose.world(port.pos) - Vec3{i % 2 ? 0. : 20., 0, 0}.rotated(yaw);
        layout.objects.emplace(i + 2, Object{i + 2, "short", {start, yaw}});
    }
    Object engine{8, "engine"};
    engine.at = {1, path, 14, 1};
    engine.running = true;
    engine.speed = 20;
    layout.objects.emplace(8, engine);
    Object coach{9, "car"};
    coach.at = {2 + 2 * path, 0, 18, 1};
    coach.parent = 8;
    layout.objects.emplace(9, coach);
    return layout;
}

void migrateLine(int path, double elevation) {
    const auto original = legacyTower(path, elevation);
    const Pose pose = original.objects.at(1).pose;
    const Vec3 expected = pose.world(rails().at("fixture.tower").paths[path].sample(14).pos);
    Sandbox game;
    EXPECT(game.load(legacyBytes(original)));
    EXPECT(game.network().links().size() == 6 && game.layout().objects.size() == 10);
    const auto& deck = game.layout().objects.at(1);
    EXPECT(deck.key == (elevation ? "crossing.compact" : "tower"));
    const auto& engine = game.layout().objects.at(8);
    EXPECT(engine.running && (game.network().sample(engine.at).pos - expected).length() < .001);
    EXPECT(engine.at.id == (path ? 1 : 10) && engine.at.path == (path ? path - 1 : 0));
    const auto& lower = game.layout().objects.at(10);
    EXPECT(lower.key == "short" && (lower.pose.pos - pose.pos).length() < .001 && lower.pose.yaw == pose.yaw);

    const auto converted = game.save();
    Sandbox restored;
    EXPECT(converted[4] == 3 && restored.load(converted) && restored.save() == converted);
    EXPECT(restored.store(1) == (path == 0));
    restored.tick(.25);
    const auto& coach = restored.layout().objects.at(9);
    EXPECT(coach.parent == 8 && coach.at.id == engine.at.id && coach.at.path == engine.at.path);
    restored.tick(.25);
    EXPECT(restored.layout().objects.at(8).at.id == 3 + 2 * path);
}

void validation() {
    Sandbox game;
    Layout emptyArch;
    emptyArch.objects.emplace(1, Object{1, "tower", {{200, 300, 0}, 0}});
    const auto good = encodeLayout(emptyArch, emptyArch.network());
    EXPECT(game.load(good) && game.layout().objects.size() == 1);

    for (double z : {-1., .01, 12.}) {
        emptyArch.objects.at(1).pose.pos.z = z;
        EXPECT(!game.load(encodeLayout(emptyArch, emptyArch.network())));
    }
    auto malformed = legacyTower(0, 0);
    malformed.objects.at(8).at.id = 10; // Dangling ID that the new short would otherwise occupy.
    EXPECT(!game.load(legacyBytes(malformed)));
    auto stale = legacyBytes(legacyTower(0, 0));
    stale[stale.size() - 4] ^= 1; // Point a valid link at the wrong side of a straight.
    EXPECT(!game.load(stale) && game.save() == good);

    emptyArch.objects.at(1).stored = true;
    EXPECT(game.load(legacyBytes(emptyArch)) && game.layout().objects.size() == 1);
    EXPECT(!game.layout().get(1));
}
} // namespace

int main() {
    installLegacyFixture();
    for (int route : {0, 1, 2}) {
        migrateLine(route, 0);
        migrateLine(route, 12);
    }
    validation();
    std::cout << "Tower save tests passed\n";
}
