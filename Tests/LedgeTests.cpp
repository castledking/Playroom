#include "Sandbox.h"
#include <cstdlib>
#include <iostream>

namespace {
using namespace play;

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "LedgeTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define REQUIRE(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)

bool near(Vec3 a, Vec3 b) {
    return (a - b).length() < .001;
}

Vec3 socket(const Object& o, int index) {
    return o.pose.world(rails().at(o.key).ports.at(index).pos);
}

Room phoneRoom() {
    auto room = makeRoom();
    room.spawn = {room.phoneSpot().x, room.width - 190, 0};
    room.spawnYaw = 90;
    return room;
}

struct Ledge {
    Room room = phoneRoom();
    Sandbox s{room};
    Vec3 joint;

    explicit Ledge(double awayFromWall = 0) {
        // A saved socket above the phone can be off the 5 cm grid in all three axes.
        const auto phone = room.phoneSpot();
        joint = {phone.x + longRun / 2 + .875, phone.y + 1.25 - awayFromWall, 13 * railRise};
        Layout layout = s.layout();
        const Id id = layout.next++;
        layout.objects.emplace(id, Object{id, "long", {joint - Vec3{longRun, 0, 0}, 0}});
        REQUIRE(s.load(encodeLayout(layout, layout.network())));
        s.press("b");
        s.press("g");
        aimAt(joint);
    }

    void aimAt(Vec3 point) {
        const auto eye = s.camera();
        const auto d = point + Vec3{0, 0, bedTop} - eye.pos;
        s.look(deg(std::atan2(d.y, d.x)) - eye.yaw, deg(std::atan2(d.z, std::hypot(d.x, d.y))) - eye.pitch);
    }

    const Object& snapped(int end) const {
        const auto& p = s.preview();
        REQUIRE(p.valid && p.connections == 1);
        REQUIRE(near(socket(p.object, end), joint));
        return p.object;
    }
};

void phoneDescent() {
    Ledge ledge;
    auto& s = ledge.s;
    REQUIRE(s.retrieve("incline"));
    const Vec3 uphill = socket(ledge.snapped(0), 1);
    REQUIRE(near(uphill, ledge.joint + Vec3{longRun, 0, railRise}));
    s.press("x");
    const Vec3 step{longRun, 0, -railRise};
    REQUIRE(near(socket(ledge.snapped(1), 0), ledge.joint + step));
    s.press("lmb");
    s.press("f");
    REQUIRE(s.network().links().size() == 2);
    const auto& last = s.layout().objects.rbegin()->second;
    REQUIRE(last.key == "incline");
    REQUIRE(near(socket(last, 1), ledge.joint + step));
    const Vec3 landing = socket(last, 0);
    REQUIRE(near(landing, ledge.joint + step * 2));
    REQUIRE(std::abs(landing.z - ledge.room.ledgeHeight()) < .001);
    REQUIRE(s.retrieve("long") && s.extend());
    const auto& level = s.layout().objects.rbegin()->second;
    REQUIRE(near(socket(level, 0), landing));
    REQUIRE(std::abs(socket(level, 1).z - ledge.room.ledgeHeight()) < .001);
    const Vec3 middle = ledge.joint + step;
    ledge.aimAt(middle);
    REQUIRE(s.retrieve("support") && s.place());
    const auto& post = s.layout().objects.rbegin()->second;
    REQUIRE(std::abs(post.pose.pos.z - ledge.room.ledgeHeight()) < .001);
    REQUIRE(near(post.pose.world({0, 0, railRise}), middle));
    const auto bytes = s.save();
    REQUIRE(s.load(bytes) && s.save() == bytes);
}

void keyboardDescent() {
    Ledge ledge;
    auto& s = ledge.s;
    s.press("lmb");
    REQUIRE(s.retrieve("incline"));
    s.press("f", false, true);
    REQUIRE(s.network().links().size() == 1);
    const auto& last = s.layout().objects.rbegin()->second;
    REQUIRE(near(socket(last, 1), ledge.joint));
    REQUIRE(near(socket(last, 0), ledge.joint + Vec3{longRun, 0, -railRise}));
}

void flipCurves() {
    // Leave room to turn either way, so wall collisions cannot decide which end snaps.
    Ledge ledge(2 * curveRadius);
    for (const std::string key : {"curve", "incline.left", "incline.right"}) {
        auto& s = ledge.s;
        REQUIRE(s.retrieve(key));
        const auto forward = socket(ledge.snapped(0), 1) - ledge.joint;
        s.press("x");
        const auto reverse = socket(ledge.snapped(1), 0) - ledge.joint;
        REQUIRE(forward.x > 0 && std::abs(forward.y) > 1);
        REQUIRE(near(reverse, {forward.x, -forward.y, -forward.z}));
        s.press("x");
        REQUIRE(near(socket(ledge.snapped(0), 1), ledge.joint + forward));
        s.press("escape");
    }
}

void strutsOnShelf(bool aimAgain) {
    Ledge ledge;
    auto& s = ledge.s;
    const Vec3 foot{ledge.joint.x, ledge.joint.y, ledge.room.ledgeHeight()};
    const Vec3 rise{0, 0, railRise};
    const auto key = aimAgain ? "support" : "strut";
    REQUIRE(s.retrieve(key));
    const auto& p = s.preview();
    REQUIRE(p.valid && p.seated && p.joint && near(p.joint->pos, ledge.joint));
    REQUIRE(near(p.object.pose.pos, foot));
    REQUIRE(s.place());
    const Id next = s.layout().next;
    if (aimAgain) {
        // Keep aiming at the same off-grid divider as the stack grows.
        REQUIRE(s.retrieve(key));
        const auto& upper = s.preview();
        REQUIRE(upper.valid && upper.seated && upper.joint && near(upper.joint->pos, ledge.joint));
        REQUIRE(near(upper.object.pose.pos, foot + rise));
        REQUIRE(s.place());
    } else {
        s.press("f");
    }
    const auto* second = s.layout().get(next);
    REQUIRE(second && second->key == key && near(second->pose.pos, foot + rise));
    REQUIRE(near(second->pose.pos + rise, ledge.joint));
    // Picking up the base should leave its original seat available under the upper strut.
    REQUIRE(s.retrieve(key, next - 1));
    REQUIRE(s.preview().valid && near(s.preview().object.pose.pos, foot));
    REQUIRE(s.place());
    REQUIRE(near(s.layout().get(next)->pose.pos, foot + rise));
}
} // namespace

int main() {
    keyboardDescent();
    phoneDescent();
    flipCurves();
    strutsOnShelf(false);
    strutsOnShelf(true);
    std::cout << "Ledge tests passed\n";
}
