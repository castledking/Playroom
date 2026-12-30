#include "Sandbox.h"

#include <cstdlib>
#include <iostream>

namespace {
using namespace play;

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "InventoryTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define REQUIRE(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)

Room room() {
    Room result = makeRoom();
    result.spawn = {155, 310, 0};
    result.spawnYaw = 0;
    return result;
}

void lookAt(Sandbox& s, Vec3 target) {
    const Camera eye = s.camera();
    const Vec3 d = target - eye.pos;
    s.look(deg(std::atan2(d.y, d.x)) - eye.yaw, deg(std::atan2(d.z, std::hypot(d.x, d.y))) - eye.pitch);
}

// Count stored objects too. Returning a unique toy should never allocate another ID.
int copies(const Sandbox& s, const std::string& key) {
    int count = 0;
    for (const auto& [id, item] : s.layout().objects) {
        if (item.key == key) {
            ++count;
        }
    }
    return count;
}

void limitedPiece(const std::string& key, const std::string& query) {
    Sandbox s(room());
    lookAt(s, {240, 250, 0});
    REQUIRE(s.retrieve(key));
    s.press("escape");
    if (key == "metric.tower") {
        s.press("7");
    } else {
        REQUIRE(s.retrieve(key));
    }
    REQUIRE(s.preview().object.key == key && s.place());
    const Id id = s.layout().objects.rbegin()->first;
    const auto placed = s.save();
    lookAt(s, {325, 410, 0});
    REQUIRE(!s.focus().id); // Ctrl+D targets the selected piece on clear floor.
    s.press("d", true);
    REQUIRE(s.preview().object.key.empty());
    if (key == "metric.tower") {
        s.press("7");
        REQUIRE(s.preview().object.key.empty());
    }
    REQUIRE(!s.retrieve(key) && s.save() == placed);

    REQUIRE(s.retrieve(key, id) && s.place());
    REQUIRE(s.layout().get(id) && copies(s, key) == 1);
    const auto moved = s.save();
    REQUIRE(moved != placed);
    s.undo();
    REQUIRE(s.save() == placed);
    s.undo(true);
    REQUIRE(s.save() == moved);
    REQUIRE(s.store(id));
    const auto stored = s.save();
    if (key == "metric.tower") {
        s.press("7");
        REQUIRE(s.preview().object.id == id);
        s.press("escape");
        REQUIRE(s.save() == stored);
    }

    Sandbox resumed(room());
    REQUIRE(resumed.load(stored) && !resumed.layout().get(id));
    lookAt(resumed, {240, 250, 0});
    // Only the old integrated mountain needs to come back through storage.
    resumed.press(key == "mountain" ? "l" : "tab");
    for (char c : query) {
        resumed.press(c == ' ' ? "space" : std::string(1, c));
    }
    resumed.press("enter");
    REQUIRE(resumed.preview().object.id == id && resumed.place());
    REQUIRE(resumed.layout().get(id) && copies(resumed, key) == 1);
    resumed.undo();
    REQUIRE(resumed.save() == stored);
    resumed.undo(true);
    REQUIRE(resumed.layout().get(id) && !resumed.retrieve(key));

    Sandbox other(room());
    REQUIRE(other.retrieve(key)); // Stock belongs to each layout independently.
    REQUIRE(other.load(resumed.save()));
    REQUIRE(other.layout().get(id) && !other.retrieve(key));
}

void summitExtension(const std::string& base, const std::string& partner) {
    Sandbox s(room());
    lookAt(s, {325, 410, 0});
    REQUIRE(s.retrieve(partner) && s.place());
    const Id id = s.layout().objects.rbegin()->first;
    lookAt(s, {240, 250, 0});
    REQUIRE(s.retrieve(base) && s.place());
    const Id baseId = s.layout().objects.rbegin()->first;
    REQUIRE(s.network().links().empty());
    const bool fromBase = base == "mountain.base";
    const auto before = s.save();
    s.press("f", false, fromBase);
    REQUIRE(s.save() == before);

    // Returning the partner lets F (or Shift+F from the base) reuse the same toy.
    REQUIRE(s.store(id));
    s.press("f", false, fromBase);
    REQUIRE(s.layout().get(id) && copies(s, partner) == 1);
    const auto& prop = *s.layout().get(fromBase ? baseId : id);
    const auto& ramp = *s.layout().get(fromBase ? id : baseId);
    const auto& top = rails().at(ramp.key).ports.at(1);
    REQUIRE(!prop.rail() && s.network().links().empty());
    REQUIRE((ramp.pose.world(top.pos) - prop.pose.world({0, 0, mountainRise})).length() < .001);
}

void mountainRadiiShareStock() {
    for (bool oldFirst : {true, false}) {
        const std::string first = oldFirst ? "legacy.incline.mountain" : "incline.mountain";
        const std::string second = oldFirst ? "incline.mountain" : "legacy.incline.mountain";
        Sandbox s(room());
        lookAt(s, {240, 250, 0});
        REQUIRE(s.retrieve(first) && s.place());
        const auto id = s.layout().objects.rbegin()->first;
        REQUIRE(!s.retrieve(second));
        const auto before = s.save();
        REQUIRE(s.store(id));
        REQUIRE(s.retrieve(second) && s.preview().object.id == id && s.place());
        REQUIRE(copies(s, first) == 0 && copies(s, second) == 1);
        REQUIRE(s.layout().get(id)->key == second && !s.retrieve(first));
        s.undo();
        s.undo();
        REQUIRE(s.save() == before);
    }
}

void ordinaryPieces() {
    for (const auto& key : {"short", "incline.left", "hill.straight", "bridge.red"}) {
        Sandbox s(room());
        lookAt(s, {240, 250, 0});
        REQUIRE(s.retrieve(key) && s.place());
        lookAt(s, {325, 410, 0});
        s.press("d", true);
        REQUIRE(s.preview().object.key == key && s.place());
        REQUIRE(copies(s, key) == 2);
    }
}
} // namespace

int main() {
    limitedPiece("metric.tower", "bell tower");
    limitedPiece("alpine.end", "mountain curl");
    limitedPiece("alpine.lodge", "mountain lodge");
    limitedPiece("mountain.base", "mountain base");
    limitedPiece("mountain", "mountain");
    limitedPiece("incline.mountain", "mount inc");
    summitExtension("mountain.base", "incline.mountain");
    summitExtension("incline.mountain", "mountain.base");
    mountainRadiiShareStock();
    ordinaryPieces();
    std::cout << "Inventory tests passed\n";
}
