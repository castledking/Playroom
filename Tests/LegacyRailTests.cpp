#include "Sandbox.h"
#include <cstdlib>
#include <iostream>

namespace {
using namespace play;

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "LegacyRailTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define EXPECT(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)

// A v2 turnout followed by a curve ended 48 cm forward and 38 cm to the right.
// Keep these old socket coordinates independent of the current catalogue.
std::vector<uint8_t> originalBytes() {
    const double diagonal = 38. / std::sqrt(2.);
    Layout layout;
    layout.objects.emplace(1, Object{1, "right", {{300, 250, 0}, 0}, 1});
    layout.objects.emplace(2, Object{2, "curve", {{310 + diagonal, 288 - diagonal, 0}, 45}});
    layout.objects.emplace(3, Object{3, "short", {{348, 288, 0}, 90}});
    Object engine{4, "engine"};
    engine.at = {1, 1, 25, 1};
    engine.running = true;
    engine.speed = 20;
    layout.objects.emplace(4, engine);
    for (const auto* key : {"left", "incline.left", "incline.right", "incline.mountain", "hill.curve"}) {
        const Id id = static_cast<Id>(layout.objects.size()) + 1;
        layout.objects.emplace(id, Object{id, key, {}, 0, true});
    }
    auto original = layout;
    original.objects.at(1).key = "legacy.right";
    original.objects.at(2).key = "legacy.curve";
    const auto graph = original.network();
    EXPECT(graph.links().size() == 2);
    auto bytes = encodeLayout(layout, graph);
    bytes[4] = 2;
    return bytes;
}

void repairCatalogue() {
    auto findOldCurve = [](Sandbox& session) {
        session.press("tab");
        for (char c : std::string("legacy curve")) {
            session.press(c == ' ' ? "space" : std::string(1, c));
        }
        session.press("enter");
    };
    Sandbox fresh;
    findOldCurve(fresh);
    EXPECT(fresh.preview().object.key.empty());

    Sandbox old;
    EXPECT(old.load(originalBytes()));
    findOldCurve(old);
    EXPECT(old.preview().object.key == "legacy.curve");
    old.press("escape");
    old.press("1");
    EXPECT(old.preview().object.key == "curve");

    // A stored piece must still be replaceable after the last old track is lifted.
    Layout library;
    library.objects.emplace(1, Object{1, "legacy.curve", {}, 0, true});
    Sandbox stored;
    EXPECT(stored.load(encodeLayout(library, library.network())));
    findOldCurve(stored);
    EXPECT(stored.preview().object.key == "legacy.curve");
}

void migrate(uint8_t version) {
    Sandbox first;
    auto bytes = originalBytes();
    bytes[4] = version;
    EXPECT(first.load(bytes));
    const auto& items = first.layout().objects;
    EXPECT(items.at(1).key == "legacy.right" && items.at(1).branch == 1);
    EXPECT(items.at(2).key == "legacy.curve" && items.at(3).key == "short");
    Id id = 5;
    for (const auto* key : {"legacy.left", "legacy.incline.left", "legacy.incline.right",
                            "legacy.incline.mountain", "legacy.hill.curve"}) {
        EXPECT(items.at(id).key == key && items.at(id).stored);
        ++id;
    }
    const auto engine = items.at(4).at;
    EXPECT(engine.id == 1 && engine.path == 1 && engine.distance == 25 && engine.facing == 1);
    // Sampled from the original cubic at 25 cm. Checking just the endpoints
    // would miss a changed path underneath a parked or moving train.
    const auto at = first.network().sample(engine);
    EXPECT((at.pos - Vec3{324.649736811, 253.360809953, 0}).length() < .00001);
    EXPECT((at.tangent - Vec3{.939313788, .343059189, 0}).length() < .00001);

    auto mixed = first.layout();
    mixed.objects.emplace(10, Object{10, "curve", {{348, 308, 0}, 90}});
    const auto current = encodeLayout(mixed, mixed.network());
    Sandbox restored;
    EXPECT(current[4] == 3 && restored.load(current) && restored.save() == current);
    EXPECT(restored.network().links().size() == 3);
    EXPECT(restored.layout().objects.at(10).key == "curve");
    auto train = engine;
    EXPECT(restored.network().advance(train, 70) && train.id == 10);
    EXPECT(restored.network().advance(train, -70) && train.id == 1 && train.path == 1);
    EXPECT((restored.network().sample(train).pos - at.pos).length() < .00001);
    bytes[bytes.size() - 4] ^= 1; // A stale link cannot change the live layout.
    EXPECT(!restored.load(bytes) && restored.save() == current);
    for (uint8_t invalid : {0, 4}) {
        auto bad = current;
        bad[4] = invalid;
        EXPECT(!restored.load(bad) && restored.save() == current);
    }
}
} // namespace

int main() {
    migrate(1);
    migrate(2);
    repairCatalogue();
    std::cout << "Legacy rail migration passed\n";
}
