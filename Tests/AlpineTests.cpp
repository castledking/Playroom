#include "Sandbox.h"

#include <cstdlib>
#include <iostream>

namespace {
using namespace play;

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "AlpineTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define REQUIRE(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)

bool near(Vec3 a, Vec3 b) {
    return (a - b).length() < .001;
}

void dimensions() {
    for (const auto& [key, length] : {std::pair{"metric.short", 7.62}, std::pair{"metric.standard", 15.24},
                                      std::pair{"metric.extra", 22.86}}) {
        const auto& line = rails().at(key).paths.front();
        REQUIRE(near(line.sample(line.length).pos, {length, 0, 0}));
    }
    for (const auto& [key, radius] :
         {std::pair{"metric.curve", metric::standardRadius}, std::pair{"metric.jumbo", metric::jumboRadius}}) {
        const auto& arc = rails().at(key).paths.front();
        REQUIRE(std::abs(arc.length - pi * radius / 2) < .001);
        REQUIRE(near(arc.sample(arc.length).pos, {radius, radius, 0}));
        REQUIRE(near(arc.sample(arc.length).tangent, {0, 1, 0}));
    }
    const auto& incline = rails().at("metric.incline").paths.front();
    REQUIRE(near(incline.sample(0).tangent, {1, 0, 0}));
    REQUIRE(near(incline.sample(incline.length).pos, {38.1, 0, 10.2}));
    REQUIRE(near(incline.sample(incline.length).tangent, {1, 0, 0}));
    for (const auto& [key, levels] : {std::pair{"alpine.approach", 1}, std::pair{"alpine.ramp", 2}}) {
        const auto& path = rails().at(key).paths.front();
        const auto start = path.sample(0), end = path.sample(path.length);
        REQUIRE(near(end.pos - start.pos, {45.72, 0, 10.2 * levels}));
        REQUIRE(near(start.tangent, {1, 0, 0}) && near(end.tangent, {1, 0, 0}));
    }
    for (const auto& [key, length] : {std::pair{"mountain.buffer", 8.}, std::pair{"mountain.stop", 24.}}) {
        const auto& stop = rails().at(key);
        REQUIRE(stop.paths.front().to < 0 && std::abs(stop.paths.front().length - length) < .001);
        REQUIRE(std::abs(stop.bufferLength - 8) < .001);
    }
    const auto& tower = rails().at("metric.tower");
    REQUIRE(near(tower.ports.at(4).pos, {towerHalfSpan, -towerHalfSpan, 20.4}));
    REQUIRE(near(tower.ports.at(5).pos, {towerHalfSpan, towerHalfSpan, 20.4}));
}

void groundAndSupports() {
    const Graph empty;
    for (const char* key : {"alpine.curl", "alpine.end", "alpine.hill"}) {
        REQUIRE(empty.snap({1, key, {}}, 0).valid);
        REQUIRE(!empty.snap({1, key, {{0, 0, metric::rise}}}).valid);
    }
    for (const char* key : {"alpine.curl", "alpine.end"}) {
        Graph graph;
        graph.build({{1, key, {}}});
        int posts = 0;
        for (const auto& shape : trackShapes(key, 0)) {
            if (shape.form != Form::Cylinder || !shape.solid) {
                continue;
            }
            REQUIRE(std::abs(shape.center.z - shape.size.z / 2) < .001);
            REQUIRE(shape.size.z > 0 && shape.size.z < metric::rise);
            Vec3 top = shape.center + Vec3{0, 0, shape.size.z / 2};
            auto cursor = graph.nearest(top);
            REQUIRE(cursor && (graph.sample(*cursor).pos - top).length() < .05);
            ++posts;
        }
        REQUIRE(posts == 2);
    }
}

Object extend(Sandbox& s, const std::string& key) {
    require(s.extend(), ("Extend to " + key).c_str(), __LINE__);
    const Object& part = s.layout().objects.rbegin()->second;
    REQUIRE(!part.stored && part.key == key);
    return part;
}

void bareMountain(const Sandbox& s, const Object& scenery) {
    const auto* base = s.layout().get(scenery.id);
    REQUIRE(base && base->key == scenery.key && mountainBase(base->key) && !base->rail());
    REQUIRE(base->pose.pos.z == 0 && near(base->pose.pos, scenery.pose.pos));
    REQUIRE(!s.network().valid({scenery.id}));
    REQUIRE(!s.network().nearest(summitPose(scenery).world({12, 0, 0}), .01));
}

std::vector<Id> driveToStop(Sandbox& s, Id id, bool reverse = false) {
    REQUIRE(s.operate(id));
    REQUIRE(s.layout().get(id) && s.layout().get(id)->running);
    if (reverse) {
        s.press("x");
    }
    std::vector<Id> visited;
    for (int frame = 0; frame < 1800; ++frame) {
        const Object& train = s.layout().objects.at(id);
        if (visited.empty() || visited.back() != train.at.id) {
            visited.push_back(train.at.id);
        }
        if (!train.running) {
            break;
        }
        s.tick(1. / 60.);
    }
    REQUIRE(!s.layout().get(id)->running);
    return visited;
}

void mountainRun() {
    Sandbox s;
    s.enterBuildView({{200, 300, 100}, 0, -45, 90});
    REQUIRE(s.retrieve("alpine.end") && s.place());
    const Object curl = s.layout().objects.rbegin()->second;
    REQUIRE(curl.key == "alpine.end" && curl.pose.pos.z == 0);
    const Object hill = extend(s, "alpine.hill");
    const Object approach = extend(s, "alpine.ridge");
    const Object mountain = extend(s, "mountain.peak");
    bareMountain(s, mountain);
    REQUIRE(s.network().links().size() == 2);
    // The mountain stays in place while the rail continues to its midpoint.
    REQUIRE(near(summitPose(mountain).pos, mountain.pose.world({16, 0, mountainRise})));
    REQUIRE(near(curl.pose.local(mountain.pose.pos), {halfRun, halfRun + 45.72, 0}));
    REQUIRE(std::abs(std::remainder(mountain.pose.yaw - approach.pose.yaw, 360.)) < .001);
    const Object stop = extend(s, "mountain.buffer");
    std::vector<Id> route{curl.id, hill.id, approach.id, stop.id};
    REQUIRE(s.network().links().size() == 3);
    REQUIRE(near(hill.pose.pos, curl.pose.pos));
    const auto joint = [&](int index) { return curl.pose.local(s.network().sample({route[index]}).pos); };
    REQUIRE(near(joint(1), {halfRun, -metric::jumboRadius, 10.2}));
    REQUIRE(near(joint(2), {halfRun, halfRun, 10.2}));
    REQUIRE(near(joint(3), {halfRun, halfRun + 61.72, mountainRise}));

    const auto closed = s.save();
    REQUIRE(s.operate(curl.id) && s.layout().get(curl.id)->key == "alpine.curl");
    REQUIRE(s.operate(curl.id) && s.layout().get(curl.id)->key == "alpine.end");
    REQUIRE(!s.extend());
    REQUIRE(s.operate(curl.id) && s.extend());
    REQUIRE(s.network().links().size() == 4);
    REQUIRE(!s.operate(curl.id));
    REQUIRE(s.layout().get(curl.id)->key == "alpine.curl");

    REQUIRE(s.load(closed));
    Layout layout = s.layout();
    const Id id = layout.next++;
    Object engine{id, "engine"};
    engine.at = {curl.id, 0, 10, 1};
    layout.objects.emplace(id, engine);
    REQUIRE(s.load(encodeLayout(layout, layout.network())));
    REQUIRE(driveToStop(s, id) == route);
    Sandbox restored;
    REQUIRE(restored.load(s.save()));
    const auto& end = rails().at("mountain.buffer").paths.front();
    REQUIRE(restored.layout().get(mountain.id) && !restored.layout().get(mountain.id)->rail());
    REQUIRE(restored.layout().get(id));
    const auto& train = *restored.layout().get(id);
    REQUIRE(train.at.id == route.back() && std::abs(train.at.distance - end.length) < .5);
    REQUIRE(std::abs(restored.network().sample(train.at).pos.z - mountainRise) < .001);
    REQUIRE(restored.network().links().size() == 3);
    REQUIRE(!restored.store(stop.id)); // The train is parked on the removable rail.

    std::reverse(route.begin(), route.end());
    REQUIRE(driveToStop(restored, id, true) == route);
    const double atStop = restored.layout().get(id)->at.distance;
    REQUIRE(atStop >= curlBuffer && atStop < curlBuffer + 1.);
}

void regularSummitTrack(bool through) {
    Sandbox s;
    s.enterBuildView({{200, 300, 100}, 0, -45, 90});
    REQUIRE(s.retrieve("alpine.hill") && s.place());
    const auto hill = s.layout().objects.rbegin()->second;
    const auto ramp = extend(s, "alpine.ridge");
    const auto peak = extend(s, "mountain.peak");
    std::vector<Id> route{hill.id, ramp.id};
    if (through) {
        REQUIRE(s.retrieve("metric.standard"));
        const auto straight = extend(s, "metric.standard");
        REQUIRE(near(straight.pose.pos, peak.pose.world({16, 0, mountainRise})));
        route.push_back(straight.id);
    }
    REQUIRE(s.retrieve("stop"));
    const auto stop = extend(s, "stop");
    route.push_back(stop.id);
    REQUIRE(near(stop.pose.pos, peak.pose.world({through ? 31.24 : 16., 0, mountainRise})));
    REQUIRE(s.network().links().size() == route.size() - 1);

    Layout layout = s.layout();
    const Id id = layout.next++;
    Object engine{id, "engine"};
    engine.at = {hill.id, 0, 10, 1};
    layout.objects.emplace(id, engine);
    REQUIRE(s.load(encodeLayout(layout, layout.network())));
    REQUIRE(driveToStop(s, id) == route);
    const auto at = s.layout().get(id)->at;
    REQUIRE(std::abs(at.distance - rails().at("stop").paths.front().length) < .5);
    REQUIRE(std::abs(s.network().sample(at).pos.z - mountainRise) < .001);
    std::reverse(route.begin(), route.end());
    REQUIRE(driveToStop(s, id, true) == route);
}

void legacyArchRamp() {
    // An existing train at the chalet should keep its cursor when the catalogue changes.
    Layout old;
    old.objects.emplace(1, Object{1, "alpine.summit", {{260, 350, 10.2}}});
    old.objects.emplace(2, Object{2, "mountain.base", {{305.72, 350, 0}}});
    old.objects.emplace(3, Object{3, "mountain.stop", {{305.72, 350, 36}}});
    Object engine{4, "engine"};
    engine.at = {3, 0, 22, 1};
    old.objects.emplace(4, engine);
    old.next = 5;
    const auto bytes = encodeLayout(old, old.network());
    Sandbox s;
    REQUIRE(s.load(bytes) && s.save() == bytes);
    REQUIRE(near(s.network().sample(s.layout().get(4)->at).pos, {327.72, 350, 36}));
    REQUIRE(driveToStop(s, 4, true) == std::vector<Id>{3, 1});
}

void legacyTwoPieceClimb() {
    Sandbox s;
    s.enterBuildView({{200, 300, 100}, 0, -45, 90});
    REQUIRE(s.retrieve("alpine.end") && s.place());
    const auto curl = s.layout().objects.rbegin()->second;
    const auto hill = extend(s, "alpine.hill");
    REQUIRE(s.retrieve("alpine.approach") && s.extend());
    const auto ramp = s.layout().objects.rbegin()->second;
    REQUIRE(s.load(s.save()));
    s.enterBuildView({ramp.pose.world({20, 0, 80}), ramp.pose.yaw, -89.5, 90});
    s.tick(0);
    REQUIRE(s.focus().id == ramp.id);
    s.press("lmb");
    REQUIRE(s.extend());
    const auto upper = s.layout().objects.rbegin()->second;
    REQUIRE(upper.key == "alpine.extension");
    REQUIRE(near(upper.pose.pos, ramp.pose.world({45.72, 0, 10.2})));
    const auto mountain = extend(s, "mountain.base");
    REQUIRE(near(mountain.pose.pos, hill.pose.world({10, 10 + 45.72 + 60.96, 0})));
    const auto stop = extend(s, "mountain.stop");
    REQUIRE(near(stop.pose.pos, mountain.pose.world({0, 0, mountainRise})));
    REQUIRE(s.network().links().size() == 4);

    const auto& standard = rails().at("metric.incline").paths.front();
    const double maxSlope = standard.sample(standard.length * .5).tangent.z;
    for (const auto& piece : {ramp, upper}) {
        const auto& path = rails().at(piece.key).paths.front();
        for (int i = 0; i <= 100; ++i) {
            const double slope = path.sample(path.length * i / 100.).tangent.z;
            REQUIRE(slope >= -.001 && slope < maxSlope);
        }
    }

    Layout layout = s.layout();
    const Id id = layout.next++;
    Object engine{id, "engine"};
    engine.at = {curl.id, 0, 10, 1};
    layout.objects.emplace(id, engine);
    REQUIRE(s.load(encodeLayout(layout, layout.network())));
    std::vector<Id> route{curl.id, hill.id, ramp.id, upper.id, stop.id};
    REQUIRE(driveToStop(s, id) == route);
    REQUIRE(s.load(s.save()));
    std::reverse(route.begin(), route.end());
    REQUIRE(driveToStop(s, id, true) == route);

    Sandbox back;
    back.enterBuildView({{200, 300, 100}, 0, -45, 90});
    REQUIRE(back.retrieve("mountain.base") && back.place());
    const auto base = back.layout().objects.rbegin()->second;
    REQUIRE(back.retrieve("alpine.extension") && back.extend());
    const auto reverse = extend(back, "alpine.approach");
    REQUIRE(near(reverse.pose.pos, base.pose.world({-60.96 - 45.72, 0, 10.2})));
    extend(back, "alpine.hill");
    extend(back, "alpine.end");
    REQUIRE(back.network().links().size() == 3);
}

void legacyDirectRamp() {
    // The retired direct climb must keep its original grade and joints on load.
    Layout old;
    const Object ramp{1, "alpine.ramp", {{300, 300, 0}}};
    const Object lodge{2, "alpine.lodge", {{345.72, 300, 0}}};
    const Object stop{3, "mountain.stop", {{345.72, 300, 20.4}}};
    old.objects.emplace(ramp.id, ramp);
    old.objects.emplace(lodge.id, lodge);
    old.objects.emplace(stop.id, stop);
    old.next = 4;
    const auto saved = encodeLayout(old, old.network());
    Sandbox s;
    REQUIRE(s.load(saved) && s.save() == saved);
    REQUIRE(s.layout().get(ramp.id) && s.layout().get(ramp.id)->key == ramp.key);
    REQUIRE(near(s.network().sample({ramp.id}).pos, ramp.pose.pos));
    REQUIRE(s.network().links().size() == 1);
    Cursor train{ramp.id};
    REQUIRE(s.network().advance(train, rails().at(ramp.key).paths.front().length + 12));
    REQUIRE(train.id == stop.id && near(s.network().sample(train).pos, lodge.pose.world({12, 0, 20.4})));
    REQUIRE(s.store(stop.id));
    bareMountain(s, lodge);
    REQUIRE(s.network().links().empty());
}

void snapApproach() {
    // Aim at the scenery without manually raising or flipping the ramp.
    Sandbox summit;
    summit.enterBuildView({{200, 300, 100}, 0, -45, 90});
    REQUIRE(summit.retrieve("mountain.peak") && summit.place());
    const Object mountain = summit.layout().objects.rbegin()->second;
    summit.enterBuildView({mountain.pose.world({20, 8, 80}), 0, -89.5, 90});
    REQUIRE(summit.retrieve("alpine.ridge"));
    REQUIRE(summit.preview().valid && summit.preview().seated);
    REQUIRE(near(summit.preview().object.pose.pos, mountain.pose.world({-45.72, 0, 10.2})));
    REQUIRE(summit.place());
    const Object approach = summit.layout().objects.rbegin()->second;
    const auto length = rails().at("alpine.ridge").paths.front().length;
    REQUIRE(
        near(summit.network().sample({approach.id, 0, length}).pos, mountain.pose.world({16, 0, mountainRise})));

    // From the other side the arch's upper connector must grab the low end.
    Sandbox arch;
    arch.enterBuildView({{200, 300, 100}, 0, -45, 90});
    REQUIRE(arch.retrieve("alpine.hill") && arch.place());
    const Object hill = arch.layout().objects.rbegin()->second;
    arch.enterBuildView({hill.pose.world({halfRun, 0, 80}), hill.pose.yaw, -89.5, 90});
    REQUIRE(arch.retrieve("alpine.ridge"));
    REQUIRE(arch.preview().valid && arch.preview().connections == 1);
    REQUIRE(near(arch.preview().object.pose.pos, hill.pose.world({halfRun, halfRun, 10.2})));
    arch.press("escape");
    arch.enterBuildView({hill.pose.world({halfRun, halfRun - .5, 80}), hill.pose.yaw + 90, -89.5, 90});
    REQUIRE(arch.retrieve("alpine.ridge"));
    REQUIRE(arch.preview().valid && arch.preview().connections == 1);
    REQUIRE(near(arch.preview().object.pose.pos, hill.pose.world({halfRun, halfRun, 10.2})));
    REQUIRE(arch.place());
    const Object climb = arch.layout().objects.rbegin()->second;
    REQUIRE(near(arch.network().sample({climb.id, 0, length}).pos,
                 hill.pose.world({halfRun, halfRun + 61.72, mountainRise})));
}

void reverseFromBareMountain() {
    Sandbox s;
    s.enterBuildView({{200, 300, 100}, 0, -45, 90});
    REQUIRE(s.retrieve("mountain.peak") && s.place());
    const Object mountain = s.layout().objects.rbegin()->second;
    s.press("f", false, true);
    const Object approach = s.layout().objects.rbegin()->second;
    REQUIRE(approach.key == "alpine.ridge");
    REQUIRE(near(approach.pose.pos, mountain.pose.world({-45.72, 0, 10.2})));
    // Both sockets are open. F should extend downhill and leave the summit bare.
    const Object hill = extend(s, "alpine.hill");
    const Object curl = extend(s, "alpine.end");
    REQUIRE(near(hill.pose.pos, curl.pose.pos));
    REQUIRE(s.network().links().size() == 2);
    bareMountain(s, mountain);
}

void replaceSummitTrack() {
    Sandbox s;
    s.enterBuildView({{200, 300, 100}, 0, -45, 90});
    REQUIRE(s.retrieve("mountain.peak"));
    s.press("pageup");
    REQUIRE(!s.preview().valid || s.preview().object.pose.pos.z == 0);
    s.press("home");
    REQUIRE(s.place());
    const Object mountain = s.layout().objects.rbegin()->second;
    bareMountain(s, mountain);
    const Object stop = extend(s, "mountain.buffer");
    REQUIRE(near(s.network().sample({stop.id}).pos, mountain.pose.world({16, 0, mountainRise})));
    REQUIRE(s.store(stop.id));
    bareMountain(s, mountain);

    const auto selectMountain = [&] {
        s.enterBuildView({mountain.pose.world({20, 8, 80}), 0, -89.5, 90});
        s.tick(0);
        REQUIRE(s.focus().id == mountain.id);
        s.press("lmb");
    };
    selectMountain();
    REQUIRE(s.retrieve("metric.standard"));
    REQUIRE(s.preview().valid && s.preview().seated);
    const Object straight = extend(s, "metric.standard");
    REQUIRE(near(s.network().sample({straight.id, 0, 12}).pos, mountain.pose.world({28, 0, mountainRise})));
    REQUIRE(s.store(straight.id));
    bareMountain(s, mountain);
    selectMountain();
    REQUIRE(s.extend());
    const auto refitted = s.network().nearest(mountain.pose.world({20, 0, mountainRise}), .01);
    REQUIRE(refitted && s.layout().get(refitted->id)->key == "mountain.buffer");

    // Building in reverse order must fit the same ramp to an occupied summit.
    selectMountain();
    s.press("f", false, true);
    const auto approach = s.network().nearest(mountain.pose.world({-45.72, 0, 10.2}), .01);
    REQUIRE(approach && s.layout().get(approach->id)->key == "alpine.ridge");
    REQUIRE(s.network().links().size() == 1);
    const Object hill = extend(s, "alpine.hill");
    const Object curl = extend(s, "alpine.end");
    REQUIRE(near(hill.pose.pos, curl.pose.pos));
    REQUIRE(s.network().links().size() == 3);
    Cursor train{curl.id, 0, curlBuffer};
    const auto length = [](const std::string& key) { return rails().at(key).paths.front().length; };
    REQUIRE(
        s.network().advance(train, length(curl.key) - curlBuffer + length(hill.key) + length("alpine.ridge") + 4));
    REQUIRE(train.id == refitted->id &&
            near(s.network().sample(train).pos, mountain.pose.world({20, 0, mountainRise})));
}

void cargoRun(const std::string& base, const std::string& loaded, double height, Vec3 hatch) {
    Layout layout;
    layout.objects.emplace(1, Object{1, "long", {{220, 250, 0}}});
    Object truck{2, "alpine.truck"};
    truck.at = {1, 0, 18, 1};
    layout.objects.emplace(2, truck);
    layout.objects.emplace(3, Object{3, base, {{320, 300, 0}}});
    const bool centered = base == "mountain.peak";
    const Pose summit = summitPose(layout.objects.at(3));
    REQUIRE(near(summit.pos, {centered ? 336. : 320., 300, height}));
    layout.objects.emplace(4, Object{4, centered ? "mountain.buffer" : "mountain.stop", summit});
    Sandbox s;
    REQUIRE(s.load(encodeLayout(layout, layout.network())));
    auto aim = [&](double x, double y) {
        s.enterBuildView({{x, y, 80}, 0, -89.5, 90});
        s.tick(0);
    };
    aim(238, 250);
    REQUIRE(s.focus().id == 2);
    const auto before = s.save();
    s.press("rmb");
    s.press("2"); // Take cargo crate, leaving E free to move the entire vehicle.
    REQUIRE(s.preview().object.key == "alpine.crate");
    REQUIRE(s.save() == before);
    s.press("escape");
    REQUIRE(s.save() == before);
    REQUIRE(s.takeCargo(2));
    aim(340, 308);
    REQUIRE(near(s.preview().object.pose.pos, hatch));
    REQUIRE(s.preview().valid && s.preview().seated && s.place());
    REQUIRE(s.layout().get(2)->key == "alpine.empty");
    REQUIRE(s.layout().get(3)->key == loaded);
    REQUIRE(!s.layout().get(3)->rail() && !s.network().valid({3}));
    REQUIRE(near(s.network().sample({4, 0, 4}).pos, summit.world({4, 0, 0})));
    REQUIRE(near(summitPose(*s.layout().get(3)).pos, summit.pos));
    const auto delivered = s.save();
    s.undo();
    REQUIRE(s.save() == before);
    s.undo(true);
    REQUIRE(s.save() == delivered);
    REQUIRE(s.load(delivered) && s.save() == delivered);
    REQUIRE(s.operate(3));
    aim(280, 280);
    REQUIRE(s.place());
    REQUIRE(s.layout().get(3)->key == base);
    const Id box = s.layout().next - 1;
    REQUIRE(s.layout().get(box)->key == "alpine.crate");
    REQUIRE(s.retrieve("alpine.crate", box));
    aim(238, 250);
    REQUIRE(s.preview().seated && s.place());
    REQUIRE(!s.layout().get(box) && s.save() == before);
    REQUIRE(s.operate(2) && !s.takeCargo(2)); // no unloading in motion
}
} // namespace

int main() {
    dimensions();
    groundAndSupports();
    mountainRun();
    regularSummitTrack(false);
    regularSummitTrack(true);
    legacyArchRamp();
    legacyTwoPieceClimb();
    legacyDirectRamp();
    snapApproach();
    reverseFromBareMountain();
    replaceSummitTrack();
    cargoRun("mountain.peak", "mountain.loaded", 36, {341.6, 309.7, 37.31});
    cargoRun("mountain.base", "mountain.tray", 36, {341.6, 309.7, 37.31});
    cargoRun("alpine.lodge", "alpine.tray", 20.4, {340.5, 308.5, 22.1});
}
