#include "Sandbox.h"

#include <cstdlib>
#include <iostream>

namespace {
using namespace play;

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "VehicleTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define EXPECT(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)
bool close(double a, double b, double tolerance = 1e-6) {
    return std::abs(a - b) < tolerance;
}
void run(Sandbox& game, int frames) {
    for (int i = 0; i < frames; ++i) {
        game.tick(1. / 60.);
    }
}
const Object& object(const Sandbox& game, Id id) {
    return game.layout().objects.at(id);
}
Vec3 position(const Sandbox& game, Id id) {
    return game.network().sample(object(game, id).at).pos;
}
Part vehiclePart(const Frame& frame, Id id) {
    for (const Part& p : frame.parts) {
        if (p.id == id) {
            return p;
        }
    }
    EXPECT(false);
    return {};
}
void expectGap(const Sandbox& game, Id head, Id tail) {
    Cursor behind = object(game, head).at;
    EXPECT(game.network().advance(behind, -16));
    EXPECT((game.network().sample(behind).pos - position(game, tail)).length() < 1e-5);
    EXPECT(object(game, tail).parent == head);
}

// Construct known layouts and feed them through the same codec as USaveGame.
// Subsequent actions use only the public sandbox commands.
void seed(Sandbox& game, const Layout& layout) {
    const auto bytes = encodeLayout(layout, layout.network());
    EXPECT(game.load(bytes));
    EXPECT(game.save() == bytes);
}
Layout parallelLines() {
    Layout layout;
    for (int i = 0; i < 6; ++i) {
        Object track{i + 1, "long", {{200. + 40 * (i % 3), 300. + 100 * (i / 3), 0}, 0}};
        layout.objects.emplace(i + 1, track);
    }
    for (Object o : {Object{10, "engine"}, Object{11, "engine"}, Object{12, "car"}, Object{13, "car"}}) {
        layout.objects.emplace(o.id, o);
    }
    layout.objects.at(10).at = {2, 0, 8, 1};
    layout.objects.at(11).at = {5, 0, 30, -1};
    layout.objects.at(12).at = {1, 0, 32, 1};
    layout.objects.at(13).at = {1, 0, 16, 1};
    return layout;
}

void distantMotion() {
    auto line = parallelLines();
    line.objects.at(10).speed = 12;
    line.objects.at(12).parent = 10;
    line.objects.at(13).parent = 12;
    Sandbox game;
    seed(game, line);
    game.enterBuildView({{680, 300, 80}, 180, -10});
    EXPECT(game.operate(10));
    Frame frame;
    double elapsed = 0;
    // Alternating render times, including the float deltas sent by Unreal.
    // All the cars cross a joint. Check every pose, even at subpixel speeds.
    for (int i = 0; i < 300; ++i) {
        const double dt = i % 3 == 0 ? 1.f / 60 : i % 3 == 1 ? 1.f / 120 : 1.f / 40;
        elapsed += dt;
        game.tick(dt);
        game.updateFrame(frame, 16. / 9);
        EXPECT(close(vehiclePart(frame, 10).pose.pos.x, 248 + 12 * elapsed));
        EXPECT(close(vehiclePart(frame, 12).pose.pos.x, 232 + 12 * elapsed));
        EXPECT(close(vehiclePart(frame, 13).pose.pos.x, 216 + 12 * elapsed));
    }
    EXPECT(game.store(11));
    game.updateFrame(frame, 1);
    EXPECT(frame.vehicles.size() == 3);
    game.undo();
    game.updateFrame(frame, 1);
    EXPECT(frame.vehicles.size() == 4);
    EXPECT(close(vehiclePart(frame, 11).pose.pos.y, 400));
}

void longDescent() {
    Layout layout;
    layout.objects.emplace(1, Object{1, "long", {{140, 300, 0}, 0}});
    for (int i = 0; i < 8; ++i) {
        const Pose base{{180 + i * longRun, 300, i * railRise}, 0};
        layout.objects.emplace(i + 2, Object{i + 2, "incline", base});
    }
    Object engine{10, "engine"};
    engine.at = {9, 0, rails().at("incline").paths.front().length, -1};
    layout.objects.emplace(engine.id, engine);
    // Eight drops should approach a similar top speed across both
    // throttle settings and frame rates.
    double reference = 0;
    for (double throttle : {2., 27.}) {
        layout.objects.at(10).speed = throttle;
        for (int fps : {30, 120}) {
            Sandbox game;
            seed(game, layout);
            EXPECT(game.operate(10));
            const auto& motor = object(game, 10);
            double peak = 0;
            for (int i = 0; motor.at.id != 1; ++i) {
                EXPECT(i < fps * 12 && motor.running);
                game.tick(1. / fps);
                peak = std::max(peak, motor.travelSpeed());
            }
            EXPECT(motor.running && motor.travelSpeed() > throttle);
            EXPECT(peak > 90 && peak < 112);
            if (reference == 0) {
                reference = peak;
            } else {
                EXPECT(close(peak, reference, 2));
            }
        }
    }
}

void multipleTrains() {
    Sandbox game;
    seed(game, parallelLines());
    EXPECT(game.couple(10)); // automatic nearest free carriage
    EXPECT(game.couple(13)); // append at the tail
    expectGap(game, 10, 12);
    expectGap(game, 12, 13);
    const auto coupled = game.save();
    EXPECT(game.retrieve("engine", 10));
    game.press("escape");
    EXPECT(game.retrieve("car", 12) && !game.preview().object.parent);
    game.press("rmb");
    EXPECT(game.save() == coupled);
    EXPECT(!game.store(1) && !game.retrieve("long", 2));
    EXPECT(game.operate(11) && game.operate(10));
    game.press("plus");
    EXPECT(close(object(game, 10).speed, 32) && close(object(game, 11).speed, 27));
    const Camera player = game.camera();
    game.press("v");
    const Camera follow = game.camera();
    EXPECT((follow.pos - player.pos).length() > 50);
    run(game, 30);
    EXPECT(close(game.camera().pos.x - follow.pos.x, 16));
    game.press("v");
    EXPECT((position(game, 10) - game.camera().pos).length() < 16);
    run(game, 30);
    game.press("v");
    EXPECT((player.pos - game.camera().pos).length() < 1e-6);
    EXPECT(close(position(game, 10).x, 280) && close(position(game, 11).x, 243));
    expectGap(game, 10, 12);
    expectGap(game, 12, 13);

    const auto rolling = game.save();
    Sandbox resumed;
    EXPECT(resumed.load(rolling));
    EXPECT(resumed.save() == rolling);
    run(game, 60);
    run(resumed, 60);
    EXPECT(resumed.save() == game.save());
    EXPECT(object(resumed, 10).running && object(resumed, 11).running);
    run(resumed, 60);
    EXPECT(!object(resumed, 10).running && !object(resumed, 11).running);
    EXPECT(close(position(resumed, 10).x, 320, .54) && close(position(resumed, 11).x, 200, .46));
    expectGap(resumed, 10, 12);
    expectGap(resumed, 12, 13);

    // The rear carriage reaches the open end first when reversing.
    EXPECT(resumed.operate(10));
    resumed.press("x");
    resumed.press("minus");
    EXPECT(close(object(resumed, 10).speed, -27));
    run(resumed, 240);
    EXPECT(!object(resumed, 10).running);
    EXPECT(close(position(resumed, 13).x, 200, .46));
    expectGap(resumed, 10, 12);
    expectGap(resumed, 12, 13);
    for (int i = 0; i < 25; ++i) {
        resumed.press("plus");
    }
    EXPECT(close(object(resumed, 10).speed, -90));
    for (int i = 0; i < 25; ++i) {
        resumed.press("minus");
    }
    EXPECT(close(object(resumed, 10).speed, -2));
    resumed.press("x");
    resumed.press("t");
    run(resumed, 60);
    resumed.press("t");
    EXPECT(!object(resumed, 10).running && close(position(resumed, 13).x, 202, .46));
}

void detachmentAndStorage() {
    Room room = makeRoom();
    room.spawn = {150, 300, 0};
    room.spawnYaw = 0;
    Sandbox game(room);
    seed(game, parallelLines());
    EXPECT(game.couple(12) && game.couple(13));
    EXPECT(game.couple(10)); // no remaining free car, release the last one
    EXPECT(!object(game, 13).parent && object(game, 12).parent == 10);
    EXPECT(game.operate(10));
    run(game, 20);
    EXPECT(close(position(game, 13).x, 216));
    expectGap(game, 10, 12);
    EXPECT(game.couple(13));
    EXPECT(game.couple(12)); // releasing an intermediate car frees its followers
    EXPECT(!object(game, 12).parent && !object(game, 13).parent);
    game.undo();
    expectGap(game, 12, 13);
    game.undo(true);
    EXPECT(!object(game, 12).parent && !object(game, 13).parent);
    EXPECT(game.couple(12) && game.couple(13));
    EXPECT(game.store(10));
    EXPECT(!game.layout().get(10) && object(game, 10).stored && !object(game, 10).running);
    EXPECT(!object(game, 12).parent && !object(game, 13).parent);
    EXPECT(!game.operate(10) && !game.couple(10));
    const auto stored = game.save();
    Sandbox resumed(room);
    EXPECT(resumed.load(stored) && resumed.save() == stored);
    EXPECT(!resumed.layout().get(10));
    for (const auto& part : resumed.frame(16. / 9).parts) {
        EXPECT(part.id != 10);
    }
    // Aim at an unoccupied part of the line and restore from the removed library.
    resumed.look(0, deg(std::atan2(-159., 160.)) + 10);
    resumed.press("l");
    resumed.press("enter");
    EXPECT(resumed.preview().object.id == 10 && resumed.preview().valid);
    EXPECT(resumed.place());
    EXPECT(resumed.layout().get(10) && !object(resumed, 10).running);
    EXPECT(object(resumed, 10).at.id == 3);
    EXPECT(resumed.layout().objects.size() == parallelLines().objects.size());
    EXPECT(resumed.store(6)); // unoccupied rail also leaves the graph
    EXPECT(resumed.network().links().size() == 3);
    EXPECT(game.load(resumed.save()) && !game.layout().get(6));
    EXPECT(game.network().links().size() == 3);
    EXPECT(!game.couple(10)); // no carriage close enough to the new seat
}

Layout junction(const std::string& key) {
    Layout result;
    const Pose joint{{240, 300, 0}, 0};
    const Port& leg = rails().at(key).ports.at(2);
    result.objects.emplace(1, Object{1, "long", {{200, 300, 0}, 0}});
    result.objects.emplace(2, Object{2, key, joint});
    result.objects.emplace(3, Object{3, "long", {{280, 300, 0}, 0}});
    result.objects.emplace(4, Object{4, "long", {joint.world(leg.pos), leg.yaw}});
    result.objects.emplace(5, Object{5, "engine"});
    result.objects.emplace(6, Object{6, "car"});
    result.objects.at(5).at = {1, 0, 36, 1};
    result.objects.at(6).at = {1, 0, 20, 1};
    return result;
}
void switches() {
    for (const auto& key : {"right", "left"}) {
        Sandbox game;
        seed(game, junction(key));
        EXPECT(game.couple(6));
        EXPECT(game.operate(2) && object(game, 2).branch == 1);
        EXPECT(game.operate(5));
        run(game, 30);
        EXPECT(object(game, 5).at.id == 2 && object(game, 5).at.path == 1);
        EXPECT(!game.operate(2) && !game.store(2));
        const auto crossing = game.save();
        Sandbox resumed;
        EXPECT(resumed.load(crossing) && resumed.save() == crossing);
        EXPECT(object(resumed, 2).branch == 1);
        run(resumed, 80);
        EXPECT(object(resumed, 5).at.id == 4 && object(resumed, 6).at.id == 2);
        EXPECT(!resumed.operate(2)); // tail still on the points
        expectGap(resumed, 5, 6);
        run(resumed, 35);
        EXPECT(object(resumed, 6).at.id == 4 && resumed.operate(2));
        EXPECT(object(resumed, 2).branch == 0);
        EXPECT(resumed.operate(5));
        resumed.press("x");
        resumed.press("t");
        run(resumed, 160);
        EXPECT(object(resumed, 5).at.id == 1 && object(resumed, 6).at.id == 1);
        expectGap(resumed, 5, 6);
        resumed.press("x");
        run(resumed, 145);
        EXPECT(object(resumed, 5).at.id == 3);
        expectGap(resumed, 5, 6);
    }
}

void reversingAcrossPoints() {
    for (int facing : {1, -1}) {
        auto layout = junction("left");
        // Enter the turnout from its inactive leg, then change direction
        // while one vehicle remains on that leg and the other is on the trunk.
        layout.objects.at(5).at = {4, 0, facing > 0 ? 25. : 9., facing};
        layout.objects.at(6).at = {4, 0, facing > 0 ? 9. : 25., facing};
        Sandbox game;
        seed(game, layout);
        EXPECT(game.couple(6) && game.operate(5));
        if (facing > 0) {
            game.press("x");
        }
        run(game, 125);
        const Id onPoints = facing > 0 ? 5 : 6;
        EXPECT(object(game, onPoints).at.id == 2 && object(game, onPoints).at.path == 1);
        EXPECT(object(game, facing > 0 ? 6 : 5).at.id == 1);
        game.press("x");
        run(game, 100);
        EXPECT(object(game, 2).branch == 0);
        EXPECT(object(game, onPoints).at.id == 4);
        EXPECT(object(game, facing > 0 ? 6 : 5).at.path == 1);
        expectGap(game, 5, 6);
    }
}

void elevatedRoute() {
    Layout layout = parallelLines();
    layout.objects.erase(6);
    layout.objects.erase(11);
    layout.objects.erase(13);
    layout.objects.at(2).key = "incline";
    layout.objects.at(3) = Object{3, "bridge", {{280, 300, railRise}, 0}};
    layout.objects.at(4) = Object{4, "incline", {{360, 300, 0}, 180}};
    layout.objects.at(5) = Object{5, "long", {{360, 300, 0}, 0}};
    for (int i = 6; i <= 9; ++i) {
        layout.objects.emplace(i, Object{i, "long", {{360. + longRun * (i - 5), 300, 0}, 0}});
    }
    layout.objects.at(10).at = {1, 0, 36, 1};
    layout.objects.at(12).at = {1, 0, 20, 1};
    Sandbox game;
    seed(game, layout);
    EXPECT(game.couple(12) && game.operate(10));
    // Compare motion at the same landmarks in either direction. On the
    // way back the carriage leads, but both vehicles move the same distance.
    auto reach = [&](double x) {
        const double direction = object(game, 10).speed > 0 ? 1 : -1;
        for (int i = 0; direction * (x - position(game, 10).x) > 0; ++i) {
            EXPECT(i < 1200 && object(game, 10).running);
            run(game, 1);
        }
        expectGap(game, 10, 12);
        return vehiclePart(game.frame(16. / 9), 10);
    };
    auto speed = [&] {
        // Arc distance avoids mistaking the shorter horizontal projection
        // on a slope for a reduction in speed.
        const Cursor before = object(game, 10).at;
        run(game, 1);
        const Cursor after = object(game, 10).at;
        EXPECT(before.id == after.id);
        return std::abs(after.distance - before.distance) * 60;
    };
    const double cruise = object(game, 10).speed;
    EXPECT(close(speed(), cruise));
    const Part climbing = reach(260);
    EXPECT(climbing.pitch > 10 && close(climbing.pose.pos.z, railRise / 2 + railTop, .5));
    EXPECT(speed() < cruise);
    const Part bridge = reach(300);
    EXPECT(close(bridge.pitch, 0) && close(bridge.pose.pos.z, railRise + railTop));
    const Part descending = reach(345);
    EXPECT(descending.pitch < -10 && speed() > cruise);
    const Part flat = reach(380); // Both cars are now past the foot of the ramp.
    EXPECT(close(flat.pitch, 0) && close(flat.pose.pos.z, railTop));
    const double coast = speed();
    EXPECT(coast > cruise);
    EXPECT(object(game, 10).travelSpeed() > cruise);
    // Saving on the run-out must not turn a temporary boost into a new
    // permanent motor setting. A manual stop and reversal clear it too.
    Sandbox resumed;
    seed(resumed, game.layout());
    EXPECT(close(object(resumed, 10).travelSpeed(), cruise));
    reach(500);
    EXPECT(std::abs(speed() - cruise) < (coast - cruise) * .25);
    EXPECT(close(object(game, 10).speed, cruise));
    game.press("x");
    reach(340);
    EXPECT(speed() < cruise);
    reach(260);
    EXPECT(speed() > cruise);
    reach(236);
    EXPECT(speed() > cruise && close(object(game, 10).speed, -cruise));
    game.press("x");
    EXPECT(close(object(game, 10).travelSpeed(), cruise));
    reach(262);
    EXPECT(object(game, 10).travelSpeed() < cruise);
    game.press("t");
    EXPECT(close(object(game, 10).travelSpeed(), 0));
    game.press("t");
    EXPECT(close(object(game, 10).travelSpeed(), cruise));
}

void downhillGravity() {
    Layout layout;
    layout.objects.emplace(1, Object{1, "long", {{200, 300, 0}, 0}});
    layout.objects.emplace(2, Object{2, "incline", {{240, 300, 0}, 0}});
    layout.objects.emplace(3, Object{3, "engine"});
    const double crest = rails().at("incline").paths.front().length;
    for (double throttle : {2., 27., -2.}) {
        // Face uphill when reversing so every run covers the same drop.
        layout.objects.at(3).at = {2, 0, crest, throttle < 0 ? 1 : -1};
        layout.objects.at(3).speed = throttle;
        Sandbox game;
        seed(game, layout);
        EXPECT(game.operate(3));
        const auto& motor = object(game, 3);
        for (int i = 0; motor.at.id == 2; ++i) {
            EXPECT(i < 180 && motor.running);
            run(game, 1);
        }
        // Even at minimum throttle, a single drop should give a clear
        // boost while staying well below the speed of a long descent.
        const double exitSpeed = std::abs(motor.travelSpeed());
        EXPECT(motor.at.id == 1 && motor.travelSpeed() * throttle > 0);
        EXPECT(exitSpeed > 55 && exitSpeed < 70);
        run(game, 6);
        EXPECT(std::abs(motor.travelSpeed()) < exitSpeed);
        EXPECT(std::abs(motor.travelSpeed()) > std::abs(throttle));
        EXPECT(close(motor.speed, throttle));
        if (throttle == 27) {
            const double coasting = motor.travelSpeed();
            for (int i = 0; i < 5; ++i) {
                game.press("minus");
            }
            EXPECT(close(motor.speed, 2) && close(motor.travelSpeed(), coasting));
            game.press("t");
            EXPECT(!motor.running && close(motor.travelSpeed(), 0));
        }
    }
}

void descendingIntoSwitch() {
    for (int facing : {-1, 1}) {
        auto layout = junction("left");
        layout.objects.at(1) = Object{1, "incline", {{240, 300, 0}, 180}};
        layout.objects.at(2).branch = 1;
        const double crest = rails().at("incline").paths.front().length;
        const Id lead = facing < 0 ? 5 : 6, tail = facing < 0 ? 6 : 5;
        layout.objects.at(lead).at = {1, 0, crest - 16, facing};
        layout.objects.at(tail).at = {1, 0, crest, facing};
        layout.objects.at(5).speed = -2. * facing;
        // A parked engine just beyond the points should stop the whole train.
        layout.objects.emplace(7, Object{7, "engine"});
        layout.objects.at(7).at = {4, 0, 30, 1};
        Sandbox game;
        seed(game, layout);
        EXPECT(game.couple(6) && game.operate(5));
        double peak = 0;
        for (int i = 0; object(game, 5).running; ++i) {
            EXPECT(i < 300);
            game.tick(1. / 30.);
            peak = std::max(peak, std::abs(object(game, 5).travelSpeed()));
            expectGap(game, 5, 6);
        }
        EXPECT(peak > 45 && peak < 65 && object(game, lead).at.id == 4);
        EXPECT(object(game, tail).at.id == 2 && object(game, tail).at.path == 1);
        const double gap = (position(game, 7) - position(game, lead)).length();
        EXPECT(gap >= 14.5 && gap < 15.25);
    }
}

double curveLean(int direction, double speed) {
    auto layout = junction(direction > 0 ? "right" : "left");
    const int outward = -direction;
    layout.objects.at(2).branch = 1;
    layout.objects.at(5).speed = speed;
    const Pose exit = layout.objects.at(4).pose;
    layout.objects.emplace(7, Object{7, "long", {exit.world({longRun, 0}), exit.yaw}});
    Sandbox game;
    seed(game, layout);
    EXPECT(game.couple(6) && game.operate(5));
    game.press("v");
    game.press("v"); // cab follows the motor body
    double previous = vehiclePart(game.frame(1), 5).roll;
    EXPECT(close(previous, 0));
    double peak = 0, coachPeak = 0, largestStep = 0;
    for (int i = 0; object(game, 6).at.id != 7; ++i) {
        EXPECT(i < 600 && object(game, 5).running);
        run(game, 1);
        const auto frame = game.frame(1);
        const double roll = vehiclePart(frame, 5).roll;
        const double coach = vehiclePart(frame, 6).roll;
        EXPECT(close(frame.camera.roll, roll * .5));
        EXPECT(std::abs(roll) <= 3.501 && std::abs(coach) <= 3.501);
        if (speed <= 27) {
            EXPECT(close(roll, 0) && close(coach, 0));
        }
        peak = std::max(peak, outward * roll);
        coachPeak = std::max(coachPeak, outward * coach);
        largestStep = std::max(largestStep, std::abs(roll - previous));
        previous = roll;
    }
    if (speed > 27) {
        EXPECT(peak > .1 && coachPeak > .1);
        EXPECT(largestStep < peak * .75);
        EXPECT(std::abs(previous) < .1 && std::abs(vehiclePart(game.frame(1), 6).roll) < .1);
    }
    expectGap(game, 5, 6);
    if (speed == 47) {
        game.press("x");
        double reversePeak = 0;
        for (int i = 0; object(game, 5).at.id != 1; ++i) {
            EXPECT(i < 300 && object(game, 5).running);
            run(game, 1);
            reversePeak = std::max(reversePeak, outward * vehiclePart(game.frame(1), 5).roll);
        }
        EXPECT(reversePeak > 2.5 && reversePeak <= 3.501);
        expectGap(game, 5, 6);
    }
    return peak;
}

void speedDependentLean() {
    curveLean(-1, 17);
    curveLean(1, 27);
    EXPECT(curveLean(-1, 47) > 2.5);
    const double moderate = curveLean(1, 40);
    EXPECT(moderate > 1.5 && moderate < 2.5 && moderate < curveLean(1, 47));
}

constexpr Id towerId = 8;

Layout throughTrack(const std::string& key) {
    Layout layout;
    layout.objects.emplace(1, Object{1, "long", {{200, 300, 0}, 0}});
    const Pose center{{240, 300, 0}, 0};
    if (key == "tower") {
        layout.objects.emplace(2, Object{2, "short", center});
        layout.objects.emplace(towerId, Object{towerId, "tower", center});
    } else {
        layout.objects.emplace(2, Object{2, key, center});
    }
    layout.objects.emplace(3, Object{3, "long", {{260, 300, 0}, 0}});
    layout.objects.emplace(10, Object{10, "engine"});
    return layout;
}

void clockTower() {
    const auto& tower = rails().at("tower");
    EXPECT(tower.ports.size() == 6 && tower.paths.size() == 3);
    for (size_t i = 0; i < tower.ports.size(); ++i) {
        EXPECT(close(tower.ports[i].pos.z, i < 4 ? railRise : 2 * railRise));
    }
    for (const auto& path : tower.paths) {
        EXPECT(close(path.length, 20) && path.traffic == Traffic::Both);
    }
    auto layout = throughTrack("tower");
    layout.objects.emplace(11, Object{11, "car"});
    layout.objects.at(10).at = {1, 0, 31, 1};
    layout.objects.at(11).at = {1, 0, 15, 1};
    Sandbox game;
    seed(game, layout);
    EXPECT(game.couple(11) && game.operate(10));
    auto onShort = [](const Sandbox& session) {
        EXPECT(object(session, 10).running);
        EXPECT(object(session, 10).at.id == 2 && object(session, 11).at.id == 2);
        EXPECT((position(session, 10) - Vec3{258, 300, 0}).length() < 1e-6);
        EXPECT((position(session, 11) - Vec3{242, 300, 0}).length() < 1e-6);
        expectGap(session, 10, 11);
    };
    run(game, 60);
    onShort(game);
    Room room = makeRoom();
    room.spawn = {150, 200, 0};
    room.spawnYaw = 0;
    Sandbox resumed(room);
    EXPECT(resumed.load(game.save()));
    onShort(resumed);
    EXPECT(!resumed.store(2)); // The separate floor track is occupied.
    EXPECT(resumed.network().links().size() == 2);

    // Move just the arch to a clear part of the floor, then put it back.
    resumed.look(0, -35);
    EXPECT(resumed.retrieve("tower", towerId) && resumed.place());
    EXPECT((object(resumed, towerId).pose.pos - object(resumed, 2).pose.pos).length() > 50);
    EXPECT(close(object(resumed, towerId).pose.pos.z, 0));
    onShort(resumed);
    resumed.undo();
    EXPECT((object(resumed, towerId).pose.pos - object(resumed, 2).pose.pos).length() < 1e-6);
    EXPECT(resumed.store(towerId));
    EXPECT(resumed.load(resumed.save()));
    EXPECT(!resumed.layout().get(towerId) && resumed.network().links().size() == 2);
    onShort(resumed);
    run(resumed, 30);
    EXPECT(object(resumed, 10).at.id == 3 && object(resumed, 11).at.id == 2);
    EXPECT(!resumed.store(2)); // The carriage is still on the short straight.
    run(resumed, 30);
    EXPECT(object(resumed, 11).at.id == 3);
    EXPECT(resumed.operate(10));
    resumed.press("x");
    EXPECT(resumed.operate(10));
    run(resumed, 60);
    onShort(resumed);
    run(resumed, 60);
    EXPECT(object(resumed, 10).at.id == 1 && object(resumed, 11).at.id == 1);
    EXPECT(close(position(resumed, 10).x, 231));
    expectGap(resumed, 10, 11);
}

Layout crossingLayout(const std::string& key) {
    auto layout = throughTrack(key);
    layout.objects.emplace(4, Object{4, "long", {{250, 250, railRise}, 90}});
    layout.objects.emplace(5, Object{5, "long", {{250, 310, railRise}, 90}});
    layout.objects.emplace(11, Object{11, "engine"});
    layout.objects.at(10).at = {1, 0, 23, 1};
    layout.objects.at(11).at = {4, 0, 23, 1};
    return layout;
}

void separatedTraffic(const Layout& layout, Id upperTrack, int upperPath, Id upperExit) {
    Sandbox game;
    seed(game, layout);
    EXPECT(game.operate(10) && game.operate(11));
    run(game, 60); // Both engines travel 27 cm to the same XY position.
    auto atCenter = [upperTrack, upperPath](const Sandbox& session) {
        for (int level : {0, 1}) {
            const auto& engine = object(session, 10 + level);
            EXPECT(engine.running && engine.at.id == (level ? upperTrack : 2));
            EXPECT(engine.at.path == (level ? upperPath : 0));
            EXPECT((position(session, engine.id) - Vec3{250, 300, level * railRise}).length() < 1e-6);
        }
    };
    atCenter(game);
    EXPECT(!game.store(upperTrack));
    EXPECT(!game.retrieve(object(game, upperTrack).key, upperTrack));
    Sandbox resumed;
    EXPECT(resumed.load(game.save()));
    atCenter(resumed);
    run(resumed, 60);
    EXPECT(object(resumed, 10).at.id == 3 && object(resumed, 11).at.id == upperExit);
    for (Id id : {10, 11}) {
        EXPECT(resumed.operate(id));
        resumed.press("x");
        EXPECT(resumed.operate(id));
    }
    run(resumed, 60);
    atCenter(resumed);
    run(resumed, 60);
    EXPECT(object(resumed, 10).at.id == 1 && object(resumed, 11).at.id == layout.objects.at(11).at.id);
    EXPECT(close(object(resumed, 10).at.distance, 23) && close(object(resumed, 11).at.distance, 23));
}

void towerCrossing() {
    auto layout = crossingLayout("tower");
    // Separate traffic can pass through every level simultaneously.
    auto threeLevels = layout;
    threeLevels.objects.emplace(6, Object{6, "long", {{250, 250, towerTop}, 90}});
    threeLevels.objects.emplace(7, Object{7, "long", {{250, 310, towerTop}, 90}});
    threeLevels.objects.emplace(12, Object{12, "engine"});
    threeLevels.objects.at(12).at = {6, 0, 23, 1};
    Sandbox stacked;
    seed(stacked, threeLevels);
    EXPECT(stacked.operate(10) && stacked.operate(11) && stacked.operate(12));
    run(stacked, 60);
    EXPECT(object(stacked, 12).at.id == towerId && object(stacked, 12).at.path == 2);
    for (int level : {0, 1, 2}) {
        EXPECT((position(stacked, 10 + level) - Vec3{250, 300, level * railRise}).length() < 1e-6);
    }
    EXPECT(stacked.load(stacked.save()));
    run(stacked, 60);
    EXPECT(object(stacked, 10).at.id == 3 && object(stacked, 11).at.id == 5 && object(stacked, 12).at.id == 7);

    layout.objects.emplace(6, Object{6, "long", {{200, 300, railRise}, 0}});
    layout.objects.emplace(7, Object{7, "long", {{260, 300, railRise}, 0}});
    separatedTraffic(layout, towerId, 0, 5);
    layout.objects.at(11).at = {6, 0, 23, 1};
    separatedTraffic(layout, towerId, 1, 7);

    // A train parked at the upper crossing blocks the perpendicular approach
    // while the floor train passes freely underneath both.
    layout.objects.emplace(12, Object{12, "engine"});
    layout.objects.at(12).at = {towerId, 0, 10, 1};
    Sandbox game;
    seed(game, layout);
    EXPECT(game.operate(10) && game.operate(11));
    run(game, 60);
    EXPECT(object(game, 10).running && close(position(game, 10).x, 250));
    EXPECT(!object(game, 11).running && object(game, 11).at.id == 6);
    const auto gap = (position(game, 11) - position(game, 12)).length();
    EXPECT(gap >= 14.5 && gap < 15);
    EXPECT(game.operate(12));
    run(game, 60);
    EXPECT(object(game, 12).at.id == 5 && game.operate(11));
    run(game, 60);
    EXPECT(object(game, 11).running && object(game, 11).at.id == 7);
}

void hillCrossing() {
    auto layout = crossingLayout("hill.straight");
    separatedTraffic(layout, 2, 1, 5);
    Sandbox game;

    // Aim down the lower tunnel with a parked train directly overhead.
    Room room = makeRoom();
    room.spawn = {210, 300, 0};
    room.spawnYaw = 0;
    Sandbox building(room);
    layout.objects.at(11).at = {2, 1, 10, 1};
    seed(building, layout);
    building.press("b");
    for (int i = 0; i < 3; ++i) {
        building.tick(.25, {0, 0, -1});
    }
    const auto camera = building.camera();
    building.look(0, deg(std::atan2(-camera.pos.z, 40.)) - camera.pitch);
    EXPECT(building.retrieve("engine", 10) && building.place());
    EXPECT(object(building, 10).at.id == 2 && object(building, 10).at.path == 0);
    EXPECT(building.retrieve("car") && !building.preview().valid);

    // The upper carriage is directly above the lower motor's coupling point.
    // It should neither change levels nor block a carriage on the correct track.
    layout.objects.at(10).at = {3, 0, 6, 1};
    layout.objects.at(11).key = "car";
    seed(game, layout);
    EXPECT(!game.couple(11));
    layout.objects.emplace(12, Object{12, "car"});
    layout.objects.at(12).at = {2, 0, 10, 1};
    seed(game, layout);
    EXPECT(game.couple(12));
    expectGap(game, 10, 12);
    EXPECT(!object(game, 11).parent && object(game, 11).at.path == 1);
}

void invalidSaves() {
    Sandbox game;
    seed(game, parallelLines());
    const auto original = game.save();
    auto reject = [&](const Layout& layout) {
        EXPECT(!game.load(encodeLayout(layout, layout.network())));
        EXPECT(game.save() == original);
    };
    auto bad = parallelLines();
    bad.objects.at(10).at.id = 900;
    reject(bad);
    bad = parallelLines();
    bad.objects.at(12).parent = 13;
    bad.objects.at(13).parent = 12;
    reject(bad);
    bad = parallelLines();
    bad.objects.at(12).parent = 10;
    bad.objects.at(13).parent = 10;
    reject(bad);
    bad = parallelLines();
    bad.objects.at(10).stored = true;
    bad.objects.at(10).running = true;
    reject(bad);
    bad = parallelLines();
    bad.objects.at(2).stored = true;
    reject(bad);
    bad = parallelLines();
    const auto stale = bad.network();
    bad.objects.at(6).pose.pos.x += .5;
    EXPECT(!game.load(encodeLayout(bad, stale)) && game.save() == original);
}

void catalogueVehicles() {
    auto room = makeRoom();
    room.items.push_back({"local.shunter", "Shunter", "trains", vehicleShapes(true), VehicleRole::Engine});
    room.items.push_back({"local.van", "Van", "trains", vehicleShapes(false), VehicleRole::Carriage});
    auto initial = parallelLines();
    initial.objects.at(10).key = "local.shunter";
    initial.objects.at(12).key = "local.van";
    Sandbox game(room);
    seed(game, initial);
    EXPECT(game.couple(10) && game.operate(10));
    run(game, 40);
    expectGap(game, 10, 12);
    Sandbox fresh(room);
    EXPECT(fresh.load(game.save()));
    EXPECT(object(fresh, 10).running && object(fresh, 12).carriage());
    Sandbox withoutCollection;
    EXPECT(!withoutCollection.load(game.save()));
}

void silverTrain() {
    // Existing passenger cars also fit the streamliner's magnetic couplers.
    auto layout = parallelLines();
    layout.objects.at(10).key = "silver.engine";
    layout.objects.at(12).key = "silver.coach";
    Sandbox game;
    seed(game, layout);
    EXPECT(object(game, 10).motor() && object(game, 12).carriage());
    EXPECT(game.operate(12) && game.couple(13) && game.operate(10));
    run(game, 90);
    expectGap(game, 10, 12);
    expectGap(game, 12, 13);
    const auto bytes = game.save();
    Sandbox resumed;
    EXPECT(resumed.load(bytes) && resumed.save() == bytes);
    EXPECT(object(resumed, 10).key == "silver.engine" && object(resumed, 10).running);
    EXPECT(object(resumed, 12).key == "silver.coach" && object(resumed, 12).parent == 10);
    EXPECT(resumed.operate(10));
    resumed.press("x");
    resumed.press("t");
    run(resumed, 90);
    EXPECT(close(position(resumed, 10).x, 248));
    expectGap(resumed, 10, 12);
    expectGap(resumed, 12, 13);
    EXPECT(resumed.operate(10) && resumed.operate(12));
    EXPECT(!object(resumed, 12).parent && !object(resumed, 13).parent);
}

void rainbowPassage() {
    Layout layout;
    for (int i = 0; i < 3; ++i) {
        layout.objects.emplace(i + 1, Object{i + 1, i == 1 ? "bridge.rainbow" : "long",
                                             {{240. + 40 * i, 300, railRise}, 0}});
    }
    layout.objects.emplace(4, Object{4, "silver.engine"});
    layout.objects.emplace(5, Object{5, "silver.coach"});
    layout.objects.at(4).at = {1, 0, 22, 1};
    layout.objects.at(5).at = {1, 0, 6, 1};
    layout.objects.at(5).parent = 4;
    Sandbox game;
    seed(game, layout);
    EXPECT(game.operate(4));
    const auto revision = game.frame(1).revision;
    bool both = false, coachOnly = false;
    Frame frame;
    for (int i = 0; i < 204; ++i) {
        game.updateFrame(frame, 1);
        const bool engine = object(game, 4).at.id == 2, coach = object(game, 5).at.id == 2;
        const auto count = std::count_if(frame.parts.begin(), frame.parts.end(), [](const Part& part) {
            return part.id == Part::lightOverlay && part.moving && part.shapes == &rainbowLights();
        });
        EXPECT(count == (engine || coach ? 1 : 0));
        EXPECT(frame.revision == revision);
        both |= engine && coach;
        coachOnly |= !engine && coach;
        run(game, 1);
    }
    EXPECT(both && coachOnly && object(game, 5).at.id == 3);
}

void bufferClearance() {
    Sandbox game;
    auto layout = parallelLines();
    layout.objects.at(11).at = {3, 0, 10, -1};
    seed(game, layout);
    EXPECT(game.operate(10) && game.operate(11));
    run(game, 100);
    EXPECT(!object(game, 10).running && !object(game, 11).running);
    EXPECT((position(game, 10) - position(game, 11)).length() >= 14.5);
    game.press("x");
    game.press("t");
    run(game, 10);
    EXPECT(object(game, 11).running);
}
} // namespace

int main() {
    distantMotion();
    multipleTrains();
    longDescent();
    detachmentAndStorage();
    switches();
    reversingAcrossPoints();
    elevatedRoute();
    downhillGravity();
    descendingIntoSwitch();
    speedDependentLean();
    clockTower();
    towerCrossing();
    hillCrossing();
    bufferClearance();
    catalogueVehicles();
    silverTrain();
    rainbowPassage();
    invalidSaves();
    std::cout << "Vehicle integration tests passed\n";
    return 0;
}
