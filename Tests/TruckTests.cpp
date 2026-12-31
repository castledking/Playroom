#include "Sandbox.h"
#include "TrackMesh.h"
#include <cstdlib>
#include <iostream>

namespace {
using namespace play;
void check(bool passed, const char* expression, int line) {
    if (!passed) {
        std::cerr << "TruckTests:" << line << " " << expression << " failed\n";
        std::exit(1);
    }
}
#define CHECK(...) check((__VA_ARGS__), #__VA_ARGS__, __LINE__)

Part model(const Sandbox& game, Id id) {
    for (const auto& p : game.frame(16. / 9).parts) {
        if (p.id == id) {
            return p;
        }
    }
    CHECK(false);
    return {};
}
void aim(Sandbox& game, double x, double y) {
    game.enterBuildView({{x, y, 68}, 0, -90});
    game.tick(0);
}
void seed(Sandbox& game, const Layout& line) {
    auto data = encodeLayout(line, line.network());
    CHECK(game.load(data));
    CHECK(game.save() == data);
}
void floorEntrance() {
    for (const std::string key : {"ramp.floor", "gray.ramp.floor"}) {
        CHECK(rails().at(key).ports.size() == 1);
        CHECK(!Graph{}.snap({1, key, {{0, 0, metric::rise}, 0}}).valid);
        Graph high;
        high.build({{1, "long", {{216, 260, railRise}, 0}}});
        CHECK(!high.snap({2, key, {{256, 260, railRise}, 0}}).valid);
        const auto mesh = trackMesh(rails().at(key), true, 0);
        const bool gray = grayTrack(key);
        CHECK(std::any_of(mesh.vertices.begin(), mesh.vertices.end(),
                          [&](const auto& v) { return v.color == unsigned(gray ? 0x78848d : 0x10664f); }));
        Sandbox game;
        Layout hill;
        hill.objects[1] = {1, "incline", {{300, 300, 0}, 0}};
        seed(game, hill);
        aim(game, 300, 300);
        CHECK(game.retrieve(key));
        CHECK(game.preview().valid && game.preview().connections == 1);
        CHECK(model(game, -2).greenRamp == !gray);
        CHECK(game.place());
        CHECK(model(game, 2).greenRamp == !gray);
        CHECK(game.store(1));
        CHECK(!model(game, 2).greenRamp);
        game.undo();
        CHECK(model(game, 2).greenRamp == !gray);
        CHECK(game.load(game.save()));
        CHECK(model(game, 2).greenRamp == !gray);
        aim(game, 385, 300);
        CHECK(game.retrieve(key));
        game.press("pageup");
        CHECK(!game.preview().valid && !game.place());
        game.press("escape");
        // Build the other way round, at a non-axis-aligned joint.
        Layout first;
        first.objects[1] = {1, key, {{310, 320, 0}, -136}};
        seed(game, first);
        CHECK(!model(game, 1).greenRamp);
        aim(game, 310, 320);
        CHECK(game.retrieve("metric.incline"));
        CHECK(game.preview().valid && game.preview().connections == 1 && game.place());
        CHECK(model(game, 1).greenRamp == !gray);
        Layout invalid = game.layout();
        invalid.objects.at(1).pose.pos.z = railRise;
        CHECK(!game.load(encodeLayout(invalid, invalid.network())));

        // Quick extend uses the single track socket, never the tapered lip.
        Sandbox quick;
        aim(quick, 300, 300);
        CHECK(quick.retrieve(key) && quick.place() && quick.extend());
        CHECK(quick.layout().objects.rbegin()->second.key == (gray ? "gray.short" : "short"));
        CHECK(quick.network().links().size() == 1);

        // Picking up the attached straight must not lift the ramp with it.
        const auto original = quick.save();
        const auto& straight = quick.layout().objects.rbegin()->second;
        const auto center = straight.pose.world({shortRun / 2, 0, 0});
        aim(quick, center.x, center.y);
        quick.press("lmb", true, true);
        CHECK(quick.selection().size() == 2);
        quick.press("e");
        CHECK(quick.preview().valid);
        quick.press("pageup");
        CHECK(!quick.preview().valid && !quick.place() && quick.save() == original);
        quick.press("escape");

        Sandbox raised;
        aim(raised, 300, 300);
        CHECK(raised.retrieve("incline") && raised.place());
        CHECK(raised.retrieve(key) && !raised.extend());
        CHECK(raised.network().links().empty());
    }
}

void crossingFloor() {
    Layout line;
    line.objects[1] = {1, "long", {{250, 300, 0}, 0}};
    line.objects[2] = {2, "ramp.floor", {{290, 300, 0}, 0}};
    line.objects[3] = {3, "gray.ramp.floor", {{350, 300, 0}, 180}};
    line.objects[4] = {4, "gray.long", {{350, 300, 0}, 0}};
    Sandbox game;
    seed(game, line);
    aim(game, 272, 300);
    CHECK(game.retrieve("alpine.truck") && game.place());
    auto truck = [&]() -> const Object& { return *game.layout().get(5); };
    CHECK(truck().at.id == 1);
    game.press("t");
    CHECK(truck().running);
    game.press("m");
    CHECK(!game.canPause() && !truck().running);
    auto go = [&](double throttle, Id target) {
        for (int i = 0; i < 300 && truck().at.id != target; ++i) {
            const Vec3 old = model(game, 5).pose.pos;
            game.tick(1. / 60, {throttle});
            CHECK((model(game, 5).pose.pos - old).length() < .8);
        }
        CHECK(truck().at.id == target);
    };
    go(1, 2);
    go(1, 0);
    CHECK(truck().pose.pos.z == 0 && truck().pose.pos.x >= 300);
    game.press("t");
    CHECK(!truck().running && !game.canPause());
    game.tick(.25, {1});
    game.press("escape");
    CHECK(game.canPause());
    const auto parked = game.save();
    CHECK(game.load(parked) && game.save() == parked);
    CHECK(truck().onFloor());
    aim(game, truck().pose.pos.x, 300);
    CHECK(game.focus().id == 5);
    game.press("rmb");
    game.press("1");
    CHECK(!game.canPause() && !game.menuOpen());
    go(1, 3);
    CHECK(truck().at.facing == -1);
    go(1, 4);
    CHECK(truck().at.facing == 1);
    game.press("t");
    CHECK(truck().running && truck().speed > 0);
    game.tick(.25);
    CHECK(truck().at.distance > 5);
    game.press("m");
    go(-1, 3);
    go(-1, 0);
    go(-1, 2);
    go(-1, 1);
    game.press("t");
    CHECK(truck().running && truck().speed < 0);
    game.press("escape");
    CHECK(game.canPause());
    CHECK(game.load(game.save()));
}

void floorControls() {
    Sandbox game;
    aim(game, 325, 270);
    CHECK(game.retrieve("engine") && !game.preview().valid);
    CHECK(game.retrieve("alpine.truck") && game.preview().object.onFloor() && game.place());
    const Id id = game.layout().next - 1;
    auto truck = [&]() -> const Object& { return *game.layout().get(id); };
    CHECK(truck().pose.pos.z == 0);
    game.press("m");
    game.tick(.25, {1, 1});
    CHECK(truck().pose.pos.x > 325 && truck().pose.pos.y > 270 && truck().pose.yaw > 10);
    const auto chase = game.camera();
    game.press("v");
    CHECK((chase.pos - game.camera().pos).length() > 10);
    game.press("m");
    CHECK(game.canPause());
    game.undo();
    CHECK(std::abs(truck().pose.pos.x - 325) < .01 && truck().pose.yaw == 0);
    CHECK(game.takeCargo(id));
    aim(game, 280, 270);
    CHECK(game.place() && truck().key == "alpine.empty");
    CHECK(game.load(game.save()));
    CHECK(game.operate(id));
    for (int i = 0; i < 50; ++i) {
        game.tick(.25, {1, 0, 0, true});
    }
    CHECK(truck().pose.pos.x > 400 && truck().pose.pos.x < 724 - 7);
    game.press("escape");
    CHECK(game.load(game.save()));
    auto bad = game.layout();
    auto invalid = [&] { return !game.load(encodeLayout(bad, bad.network())); };
    bad.objects.at(id).running = true;
    CHECK(invalid());
    bad.objects.at(id).running = false;
    bad.objects.at(id).pose.pos.z = 5;
    CHECK(invalid());
    bad.objects.at(id).pose.pos.z = 0;
    bad.objects.at(id).key = "engine";
    CHECK(invalid());
}
} // namespace

int main() {
    floorEntrance();
    crossingFloor();
    floorControls();
    std::cout << "Truck controls and floor ramps passed\n";
}
