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

// Each placed or stored copy owns its own persistent ID.
int copies(const Sandbox& s, const std::string& key) {
    int count = 0;
    for (const auto& [id, item] : s.layout().objects) {
        if (item.key == key) {
            ++count;
        }
    }
    return count;
}

void duplicatePiece(const std::string& key) {
    Sandbox s(room());
    lookAt(s, {240, 250, 0});
    REQUIRE(s.retrieve(key) && s.place());
    const Id first = s.layout().next - 1;
    const auto before = s.save();

    lookAt(s, {325, 410, 0});
    REQUIRE(!s.focus().id); // Ctrl+D targets the selected piece on clear floor.
    s.press("d", true);
    REQUIRE(s.preview().object.key == key && !s.preview().object.id && s.place());
    const Id second = s.layout().next - 1;
    REQUIRE(first != second && copies(s, key) == 2);
    s.undo();
    REQUIRE(s.save() == before);
    s.undo(true);
    REQUIRE(s.layout().get(first) && s.layout().get(second));
    REQUIRE(s.store(first) && s.layout().get(second));
    const auto stored = s.save();

    Sandbox resumed(room());
    REQUIRE(resumed.load(stored) && !resumed.layout().get(first) && resumed.layout().get(second));
    lookAt(resumed, {240, 250, 0});
    REQUIRE(resumed.retrieve(key) && !resumed.preview().object.id);
    resumed.press("escape");
    REQUIRE(resumed.save() == stored);

    // Only the storage browser should restore the specific returned copy.
    resumed.press("l");
    resumed.press("enter");
    REQUIRE(resumed.preview().object.id == first && resumed.place());
    REQUIRE(resumed.layout().get(first) && resumed.layout().get(second) && copies(resumed, key) == 2);
    resumed.undo();
    REQUIRE(resumed.save() == stored);
    resumed.undo(true);

    Sandbox other(room());
    REQUIRE(other.load(resumed.save()));
    REQUIRE(other.layout().get(first) && other.layout().get(second) && other.retrieve(key));
}

void catalogueAndHotkeys() {
    Sandbox s(room());
    lookAt(s, {240, 250, 0});
    s.press("7");
    REQUIRE(s.preview().object.key == "metric.tower" && s.place());
    const Id first = s.layout().next - 1;
    lookAt(s, {325, 410, 0});
    s.press("tab");
    for (char c : std::string("bell tower")) {
        s.press(c == ' ' ? "space" : std::string(1, c));
    }
    s.press("enter");
    REQUIRE(s.preview().object.key == "metric.tower" && !s.preview().object.id && s.place());
    REQUIRE(copies(s, "metric.tower") == 2 && s.store(first));
    s.press("7");
    REQUIRE(s.preview().object.key == "metric.tower" && !s.preview().object.id);
}

void summitExtension(const std::string& base, const std::string& partner) {
    Sandbox s(room());
    const bool fromBase = mountainBase(base);
    for (const double y : {250., 410.}) {
        lookAt(s, {265, y, 0});
        REQUIRE(s.retrieve(base) && s.place());
        const Id baseId = s.layout().next - 1;
        s.press("f", false, fromBase);
        const Id added = s.layout().next - 1;
        REQUIRE(added != baseId && s.layout().get(added)->key == partner);
        const auto& prop = *s.layout().get(fromBase ? baseId : added);
        const auto& ramp = *s.layout().get(fromBase ? added : baseId);
        const auto& top = rails().at(ramp.key).ports.at(1);
        REQUIRE(!prop.rail() && s.network().links().empty());
        REQUIRE((ramp.pose.world(top.pos) - summitPose(prop).pos).length() < .001);
    }
    REQUIRE(copies(s, base) == 2 && copies(s, partner) == 2);
    if (fromBase) {
        // A second bare summit must be recognized even when the first mountain
        // is elsewhere. F should continue downhill, not add another base.
        const Id ramp = s.layout().next - 1;
        REQUIRE(s.extend());
        const Id hill = s.layout().next - 1;
        REQUIRE(s.layout().get(hill)->key == "alpine.hill");
        REQUIRE(s.network().connected({ramp}) == std::set<Id>{ramp, hill});
    }
}

void mountainRadiiAreIndependent() {
    Sandbox s(room());
    lookAt(s, {240, 250, 0});
    REQUIRE(s.retrieve("legacy.incline.mountain") && s.place());
    const auto id = s.layout().next - 1;
    lookAt(s, {325, 410, 0});
    REQUIRE(s.retrieve("incline.mountain") && s.place());
    REQUIRE(s.store(id));
    REQUIRE(s.retrieve("incline.mountain") && !s.preview().object.id);
    REQUIRE(copies(s, "legacy.incline.mountain") == 1 && copies(s, "incline.mountain") == 1);
}
} // namespace

int main() {
    for (const auto& key :
         {"metric.tower", "tower", "alpine.end", "alpine.curl", "alpine.hill", "alpine.ridge", "mountain.peak",
          "mountain.buffer", "alpine.summit", "mountain.base", "mountain", "incline.mountain",
          "legacy.incline.mountain", "short", "incline.left", "hill.straight", "bridge.red"}) {
        duplicatePiece(key);
    }
    catalogueAndHotkeys();
    summitExtension("mountain.base", "alpine.summit");
    summitExtension("mountain.peak", "alpine.ridge");
    summitExtension("alpine.ridge", "mountain.peak");
    summitExtension("incline.mountain", "mountain.peak");
    mountainRadiiAreIndependent();
    std::cout << "Inventory tests passed\n";
}
