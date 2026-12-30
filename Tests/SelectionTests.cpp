#include "Sandbox.h"
#include <cstdlib>
#include <iostream>
#include <set>

namespace {
using namespace play;

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "SelectionTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define REQUIRE(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)

void aim(Sandbox& s, Vec3 target) {
    const auto eye = s.camera();
    const Vec3 d = target - eye.pos;
    s.look(deg(std::atan2(d.y, d.x)) - eye.yaw, deg(std::atan2(d.z, std::hypot(d.x, d.y))) - eye.pitch);
}

Room room() {
    Room result = makeRoom();
    result.spawn = {160, 275, 0};
    return result;
}

struct Line {
    Sandbox s{room()};
    Id first, second;

    Line() {
        aim(s, {220, 240, 0});
        s.press("2");
        s.press("pageup");
        REQUIRE(s.place());
        first = s.layout().next - 1;
        s.press("3");
        REQUIRE(s.extend());
        second = s.layout().next - 1;
        REQUIRE(s.network().links().size() == 1);
        s.press("escape");
    }

    void click(Id id, bool ctrl = true) {
        // Leave the near end of the long piece free for a locomotive.
        const auto* item = s.layout().get(id);
        REQUIRE(item);
        aim(s, item->pose.world({id == first ? shortRun / 2 : longRun - 6, 0, bedTop}));
        REQUIRE(s.focus().id == id);
        s.press("lmb", ctrl);
    }
    void select() {
        click(first);
        click(second);
        REQUIRE(s.selection() == std::set<Id>{first, second});
    }
};

void toggleAndStore() {
    Line line;
    auto& s = line.s;
    const auto before = s.save();
    line.click(line.first, false);
    line.click(line.second);
    REQUIRE(s.selection() == std::set<Id>{line.first, line.second});
    line.click(line.first);
    REQUIRE(s.selection() == std::set<Id>{line.second});
    s.press("escape");
    REQUIRE(s.selection().empty() && s.save() == before);
    line.select();
    aim(s, {250, 345, 0});
    s.press("delete");
    REQUIRE(s.network().links().empty());
    for (Id id : {line.first, line.second}) {
        REQUIRE(s.layout().objects.at(id).stored);
    }
    const auto removed = s.save();
    s.press("z", true);
    REQUIRE(s.save() == before);
    s.press("y", true);
    REQUIRE(s.save() == removed);
    s.press("l");
    s.press("enter");
    const Id restored = s.preview().object.id;
    REQUIRE(restored == line.first || restored == line.second);
    REQUIRE(s.place() && s.layout().get(restored));
}

void copyLine(bool duplicate) {
    Line line;
    auto& s = line.s;
    line.select();
    const auto before = s.save();
    const Id next = s.layout().next;
    if (!duplicate) {
        s.press("c", true);
        s.press("escape");
    }
    const Vec3 target{240, 340, 0};
    aim(s, target);
    REQUIRE(!s.focus().id);
    s.press(duplicate ? "d" : "v", true);
    REQUIRE(s.preview().valid && s.save() == before);
    s.press("r");
    REQUIRE(s.place());
    const auto& state = s.layout();
    REQUIRE(state.next == next + 2 && s.network().links().size() == 2);
    REQUIRE(state.get(line.first) && state.get(line.second));
    const Pose pivot{target + Vec3{0, 0, metric::rise}, 15};
    for (Id id : {next, next + 1}) {
        const auto* copy = state.get(id);
        REQUIRE(copy && (copy->key == "short" || copy->key == "long"));
        const double offset = copy->key == "short" ? 0 : shortRun;
        REQUIRE((copy->pose.pos - pivot.world({offset, 0, 0})).length() < .001);
        REQUIRE(std::abs(std::remainder(copy->pose.yaw - pivot.yaw, 360.)) < .001);
    }
    const auto copied = s.save();
    s.undo();
    REQUIRE(s.save() == before);
    s.undo(true);
    REQUIRE(s.save() == copied);
}

void moveLine() {
    Line line;
    auto& s = line.s;
    const auto before = s.save();
    const Id next = s.layout().next;
    line.click(line.second); // The first selected piece anchors the move, even with a higher ID.
    s.press("c", true);
    line.click(line.first);
    aim(s, {244, 240, 0}); // Overlap both old locations.
    s.press("e");
    s.press("r");
    REQUIRE(s.preview().valid && s.save() == before);
    const auto held = s.frame(1.6);
    REQUIRE(std::none_of(held.parts.begin(), held.parts.end(),
                         [&](const Part& p) { return p.id == line.first || p.id == line.second; }));
    REQUIRE(std::count_if(held.parts.begin(), held.parts.end(), [](const Part& p) { return p.id == -2; }) == 2);
    s.press("lmb");
    REQUIRE(s.layout().next == next && s.network().links().size() == 1);
    const Pose pivot{{244, 240, metric::rise}, 15};
    for (Id id : {line.first, line.second}) {
        const auto* o = s.layout().get(id);
        REQUIRE(o && o->key == (id == line.first ? "short" : "long"));
        REQUIRE((o->pose.pos - pivot.world({id == line.first ? -shortRun : 0., 0, 0})).length() < .001);
        REQUIRE(std::abs(std::remainder(o->pose.yaw - pivot.yaw, 360.)) < .001);
    }
    const auto moved = s.save();
    s.undo();
    REQUIRE(s.save() == before);
    s.undo(true);
    REQUIRE(s.save() == moved);

    aim(s, {245, 330, 0});
    s.press("v", true); // Moving the pair must not replace the previously copied long track.
    REQUIRE(s.place());
    REQUIRE(s.layout().next == next + 1 && s.layout().get(next)->key == "long");
    REQUIRE(std::abs(s.layout().get(next)->pose.yaw) < .001);
}

void snapApproachWithSupports() {
    Sandbox s(room());
    Layout layout = s.layout();
    auto add = [&](std::string key, Vec3 pos) {
        const Id id = layout.next++;
        layout.objects.emplace(id, Object{id, key, {pos, 0}});
        return id;
    };
    const Id track = add("short", {220, 240, 24});
    const Id end = add("long", {240, 240, 24});
    const Id foot = add("support", {240, 240, 0});
    const Id top = add("support", {240, 240, 12});
    const Vec3 joint{301.75, 317.25, 24};
    const Id fixed = add("long", joint);
    REQUIRE(s.load(encodeLayout(layout, layout.network())));
    const auto before = s.save();
    aim(s, {268, 240, 24 + bedTop});
    REQUIRE(s.focus().id == end);
    s.press("lmb", true, true);
    REQUIRE(s.selection() == std::set<Id>{track, end, foot, top});
    s.press("e");
    s.press("g");
    aim(s, joint + Vec3{0, 0, bedTop});
    REQUIRE(s.preview().connections == 1 && s.place());
    REQUIRE(s.network().links().size() == 2);
    const Vec3 shift = joint - Vec3{280, 240, 24};
    for (Id id : {track, end, foot, top, fixed}) {
        const Vec3 change = s.layout().get(id)->pose.pos - layout.get(id)->pose.pos;
        REQUIRE((change - (id == fixed ? Vec3{} : shift)).length() < .001);
    }
    s.undo();
    REQUIRE(s.save() == before);
}

void blockedMove() {
    Line line;
    auto& s = line.s;
    const auto before = s.save();
    aim(s, {270, 325, 0});
    s.press("3");
    s.press("pageup");
    REQUIRE(s.place());
    const auto withObstacle = s.save();
    line.select();
    aim(s, {230, 325, 0}); // Only the second selected piece would intersect the obstacle.
    s.press("e");
    REQUIRE(!s.preview().valid && !s.place() && s.save() == withObstacle);
    aim(s, {240, 375, 0});
    REQUIRE(s.preview().valid);
    s.press("escape");
    REQUIRE(s.preview().object.key.empty() && s.save() == withObstacle);
    s.undo(); // Neither the rejected drop nor cancellation created an undo step.
    REQUIRE(s.save() == before);
}

void rejectedEditsAreAtomic() {
    Line line;
    auto& s = line.s;
    aim(s, s.layout().get(line.second)->pose.world({10, 0, railTop}));
    REQUIRE(s.retrieve("engine") && s.place());
    s.press("escape");
    line.select();
    const auto occupied = s.save();
    s.press("delete");
    REQUIRE(s.save() == occupied); // The empty first track must survive too.
    aim(s, {250, 345, 0});
    s.press("e");
    REQUIRE(s.preview().object.key.empty() && s.save() == occupied);
}

void copyAndMoveTower() {
    Line line;
    auto& s = line.s;
    aim(s, {260, 310, 0});
    REQUIRE(s.retrieve("tower") && s.place());
    const Id tower = s.layout().next - 1;
    const auto before = s.save();
    const Id next = s.layout().next;
    const Vec3 offset = s.layout().get(tower)->pose.pos - s.layout().get(line.first)->pose.pos;
    const auto selectGroup = [&] {
        s.press("escape");
        line.click(line.first);
        aim(s, s.layout().get(tower)->pose.world({towerHalfSpan, 0, railRise + 18}));
        REQUIRE(s.focus().id == tower);
        s.press("lmb", true);
        REQUIRE(s.selection() == std::set<Id>{line.first, tower});
    };

    selectGroup();
    s.press("c", true);
    aim(s, {325, 345, 0});
    s.press("v", true);
    REQUIRE(s.place());
    REQUIRE(s.layout().next == next + 2 && s.layout().get(tower) && s.layout().get(line.first));
    REQUIRE(s.layout().get(next)->key == s.layout().get(line.first)->key);
    REQUIRE(s.layout().get(next + 1)->key == "tower");
    REQUIRE((s.layout().get(next + 1)->pose.pos - s.layout().get(next)->pose.pos - offset).length() < .001);
    s.undo();
    REQUIRE(s.save() == before);

    selectGroup();
    aim(s, {325, 345, 0});
    s.press("rmb");
    s.press("4"); // Move selection
    REQUIRE(s.place());
    REQUIRE(s.layout().next == next && s.layout().get(tower) && s.layout().get(line.first));
    REQUIRE((s.layout().get(tower)->pose.pos - s.layout().get(line.first)->pose.pos - offset).length() < .001);
    REQUIRE((s.layout().get(line.first)->pose.pos - Vec3{325, 345, metric::rise}).length() < .001);
    s.undo();
    REQUIRE(s.save() == before);
}

void trainGroup(bool move) {
    Line line;
    auto& s = line.s;
    const Pose track = s.layout().get(line.second)->pose;
    auto vehicle = [&](const char* key, double x) {
        aim(s, track.world({x, 0, railTop}));
        REQUIRE(s.retrieve(key) && s.place());
        const Id id = s.layout().next - 1;
        REQUIRE(s.layout().get(id)->at.id == line.second);
        return id;
    };
    const Id motor = vehicle("engine", 26);
    const Id car = vehicle("car", 10);
    REQUIRE(s.couple(car));
    REQUIRE(s.operate(motor));
    for (Id id : {motor, car}) {
        const auto location = s.network().sample(s.layout().get(id)->at);
        aim(s, location.pos + Vec3{0, 0, 5});
        REQUIRE(s.focus().id == id);
        s.press("lmb", true);
    }
    aim(s, track.world({1.5, 0, bedTop}));
    REQUIRE(s.focus().id == line.second);
    s.press("lmb", true);
    REQUIRE(s.selection() == std::set<Id>{line.second, motor, car});
    const auto frame = s.frame(1.6);
    REQUIRE(std::count_if(frame.parts.begin(), frame.parts.end(), [](const Part& p) { return p.id == -3; }) == 3);
    if (move) {
        const auto before = s.save();
        const Id next = s.layout().next;
        aim(s, {255, 325, 0});
        s.press("e");
        s.press("q");
        s.tick(.1); // The consist must not drive away from the held track.
        REQUIRE(s.preview().valid && s.save() == before);
        REQUIRE(s.place() && s.layout().next == next);
        const auto* engine = s.layout().get(motor);
        const auto* carriage = s.layout().get(car);
        REQUIRE(engine && engine->running && engine->at.id == line.second);
        REQUIRE(carriage && carriage->at.id == line.second && carriage->parent == motor);
        REQUIRE(s.network().links().empty());
        REQUIRE(std::abs(s.layout().get(line.second)->pose.yaw + 15) < .001);
        const auto distance = carriage->at.distance;
        s.tick(.1);
        REQUIRE(s.layout().get(car)->at.distance > distance);
        s.undo();
        REQUIRE(s.save() == before);
        return;
    }
    s.press("rmb");
    s.press("enter"); // Copy selection
    const Id next = s.layout().next;
    s.press("delete");
    REQUIRE(!s.layout().get(motor) && !s.layout().get(car) && !s.layout().get(line.second));
    aim(s, {255, 325, 0});
    s.press("v", true);
    s.press("r");
    const auto ghosts = s.frame(1.6);
    REQUIRE(std::count_if(ghosts.parts.begin(), ghosts.parts.end(),
                          [](const Part& p) { return p.id == -2 && p.valid; }) == 3);
    REQUIRE(s.place());
    REQUIRE(s.layout().next == next + 3);
    REQUIRE(s.layout().get(next)->rail());
    const auto* engine = s.layout().get(next + 1);
    const auto* carriage = s.layout().get(next + 2);
    REQUIRE(engine && engine->motor() && !engine->running && engine->at.id == next);
    REQUIRE(carriage && carriage->at.id == next && carriage->parent == engine->id);
    const double carriageDistance = carriage->at.distance;
    const auto bytes = s.save();
    REQUIRE(s.load(bytes) && s.save() == bytes && s.selection().empty());
    REQUIRE(s.operate(next + 1));
    s.tick(.1);
    REQUIRE(s.layout().get(next + 2)->at.distance > carriageDistance);
}

struct PassengerTrain {
    Sandbox game;
    PassengerTrain() {
        Layout layout;
        layout.objects.emplace(1, Object{1, "long", {{200, 300, 0}, 0}});
        layout.objects.emplace(2, Object{2, "long", {{240, 300, 0}, 0}});
        layout.objects.emplace(3, Object{3, "long", {{200, 400, 0}, 0}});
        layout.objects.emplace(4, Object{4, "long", {{240, 400, 0}, 0}});
        layout.objects.emplace(5, Object{5, "curve.90", {{280, 400, 0}, 0}});
        // IDs deliberately differ from the order on the rail.
        auto add = [&](Id id, Cursor at, Id parent) {
            Object o{id, parent ? "car" : "engine"};
            o.parent = parent;
            o.at = at;
            layout.objects.emplace(id, o);
        };
        add(10, {2, 0, 8, 1}, 0);
        add(12, {1, 0, 32, 1}, 10);
        add(11, {1, 0, 16, 1}, 12);
        add(13, {3, 0, 29, 1}, 0); // parked on the destination line
        REQUIRE(game.load(encodeLayout(layout, layout.network())));
    }
    const Object& car(Id id) const { return *game.layout().get(id); }
    Vec3 pos(Id id) const { return game.network().sample(car(id).at).pos; }
    void point(Vec3 at) {
        game.enterBuildView({at + Vec3{0, 0, 80}, 0, -90});
        game.tick(0);
    }
    void select(Id id, bool whole = false) {
        // A close-up view can be closer than the normal object holding distance.
        game.enterBuildView({pos(id) + Vec3{0, 0, 12}, 0, -90});
        REQUIRE(game.focus().id == id);
        game.press("lmb", true, whole);
    }
};

void moveTrain(bool duplicate) {
    PassengerTrain fixture;
    auto& s = fixture.game;
    REQUIRE(s.operate(10));
    const auto original = s.save();
    if (duplicate) {
        for (Id id : {12, 11, 10}) {
            fixture.select(id);
        }
    } else {
        fixture.select(12, true);
    }
    REQUIRE(s.selection() == std::set<Id>{10, 11, 12});
    s.press(duplicate ? "d" : "e", duplicate);
    REQUIRE(!s.preview().object.key.empty());
    if (!duplicate) {
        s.tick(.2);
        REQUIRE(s.save() == original);
        const auto frame = s.frame(1.6);
        REQUIRE(std::count_if(frame.parts.begin(), frame.parts.end(),
                              [](const Part& p) { return p.id == -2 && p.valid; }) == 3);
        s.press("escape");
        REQUIRE(s.save() == original && s.selection().size() == 3);
        s.press("e");
    }
    fixture.point({245, 400, 0}); // the last car would overlap the parked engine
    REQUIRE(!s.preview().valid && !s.place() && s.save() == original);
    fixture.point({205, 400, 0}); // not enough track behind the picked middle coach
    REQUIRE(!s.preview().valid && !s.place() && s.save() == original);
    fixture.point({275, 400, 0});
    REQUIRE(s.preview().valid && s.preview().object.at.id == 4);
    s.press("r");
    REQUIRE(s.preview().valid && s.preview().object.at.facing == -1);
    const auto first = s.layout().next;
    REQUIRE(s.place());
    const Id engine = duplicate ? first + 1 : 10;
    const Id middle = duplicate ? first : 12;
    const Id rear = duplicate ? first + 2 : 11;
    REQUIRE(s.layout().next == first + (duplicate ? 3 : 0));
    REQUIRE(fixture.car(engine).motor() && !fixture.car(engine).running);
    REQUIRE(fixture.car(middle).parent == engine && fixture.car(rear).parent == middle);
    REQUIRE(fixture.car(engine).at.id == 4 && fixture.car(rear).at.id == 5);
    REQUIRE((fixture.pos(middle) - Vec3{275, 400, 0}).length() < .01);
    for (Id child : {middle, rear}) {
        Cursor seat = fixture.car(fixture.car(child).parent).at;
        REQUIRE(s.network().advance(seat, -16));
        REQUIRE((s.network().sample(seat).pos - fixture.pos(child)).length() < .001);
    }
    const auto placed = s.save();
    s.undo();
    REQUIRE(s.save() == original);
    s.undo(true);
    REQUIRE(s.save() == placed && s.load(placed));
    REQUIRE(s.operate(engine));
    s.tick(.1);
    REQUIRE(fixture.pos(middle).x < 274);
}

void partialTrain() {
    PassengerTrain fixture;
    auto& s = fixture.game;
    const auto original = s.save();
    fixture.point(fixture.pos(10));
    s.press("e");
    REQUIRE(s.preview().object.id == 10 && s.save() == original);
    fixture.point({275, 400, 0});
    REQUIRE(s.place() && fixture.car(10).at.id == 4);
    REQUIRE(!fixture.car(12).parent && !fixture.car(11).parent);
    REQUIRE(fixture.car(12).at.id == 1 && fixture.car(11).at.id == 1);
    REQUIRE(s.load(s.save()));
    for (const auto& ids : {std::set<Id>{12}, {10, 12}, {10, 11}, {11, 12}}) {
        REQUIRE(s.load(original));
        for (Id id : ids) {
            fixture.select(id);
        }
        s.press("e");
        fixture.point({275, 400, 0});
        REQUIRE(s.place());
        for (Id id : {10, 11, 12}) {
            REQUIRE((fixture.car(id).at.id >= 3) == ids.contains(id));
        }
        REQUIRE(fixture.car(12).parent == (ids.contains(10) && ids.contains(12) ? 10 : 0));
        REQUIRE(!fixture.car(11).parent);
        const auto placed = s.save();
        s.undo();
        REQUIRE(s.save() == original && s.load(placed));
    }
    // A track move can split a train too. The untouched carriages have
    // to stay put on the track that was left behind.
    REQUIRE(s.load(original));
    fixture.select(10);
    fixture.point({270, 300, 0});
    s.press("lmb", true);
    REQUIRE(s.selection() == std::set<Id>{2, 10});
    s.press("e");
    fixture.point({240, 350, 0});
    REQUIRE(s.place() && std::abs(fixture.pos(10).y - 350) < .01);
    REQUIRE(!fixture.car(12).parent && !fixture.car(11).parent && s.load(s.save()));
}

void mixedObjects() {
    Line line;
    auto& s = line.s;
    aim(s, {235, 305, 0});
    REQUIRE(s.retrieve("bear") && s.place());
    const Id bear = s.layout().next - 1;
    const Pose start = s.layout().get(bear)->pose;
    line.click(line.first);
    aim(s, start.world({0, 0, 22}));
    REQUIRE(s.focus().id == bear);
    s.press("lmb", true);
    REQUIRE(!s.canPause() && s.selection().size() == 2);
    const auto original = s.save();
    const Id next = s.layout().next;
    s.press("c", true);
    aim(s, {220, 240, 0});
    s.press("v", true);
    s.press("m"); // Exact overlap must invalidate every preview and leave no partial copy.
    REQUIRE(!s.preview().valid && !s.place() && s.save() == original);
    s.press("escape");
    aim(s, {296, 283, 0});
    s.press("v", true);
    REQUIRE(s.place());
    REQUIRE(s.layout().get(next)->key == "short" && s.layout().get(next + 1)->key == "bear");
    REQUIRE((s.layout().get(next + 1)->pose.pos - s.layout().get(next)->pose.pos -
             (start.pos - s.layout().get(line.first)->pose.pos))
                .length() < .001);
    s.press("rmb");
    s.press("3"); // Return the new selection to storage.
    REQUIRE(!s.layout().get(next) && !s.layout().get(next + 1));
    REQUIRE(s.layout().get(bear) && s.layout().get(line.first));
    s.undo();
    s.undo();
    REQUIRE(s.save() == original);
}

} // namespace

int main() {
    toggleAndStore();
    copyLine(false);
    copyLine(true);
    moveLine();
    snapApproachWithSupports();
    blockedMove();
    rejectedEditsAreAtomic();
    copyAndMoveTower();
    trainGroup(false);
    trainGroup(true);
    moveTrain(false);
    moveTrain(true);
    partialTrain();
    mixedObjects();
    std::cout << "Selection tests passed\n";
}
