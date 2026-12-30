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
    const auto& stop = rails().at("mountain.stop");
    REQUIRE(stop.paths.front().to < 0 && std::abs(stop.paths.front().length - 24) < .001);
    REQUIRE(std::abs(stop.bufferLength - 8) < .001);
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

void bareLodge(const Sandbox& s, const Object& lodge) {
    const auto* base = s.layout().get(lodge.id);
    REQUIRE(base && base->key == "alpine.lodge" && !base->rail());
    REQUIRE(base->pose.pos.z == 0 && near(base->pose.pos, lodge.pose.pos));
    REQUIRE(!s.network().valid({lodge.id}));
    REQUIRE(!s.network().nearest(lodge.pose.world({12, 0, 20.4}), .01));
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
    const Object approach = extend(s, "alpine.approach");
    const Object lodge = extend(s, "alpine.lodge");
    bareLodge(s, lodge);
    REQUIRE(s.network().links().size() == 2);
    REQUIRE(near(curl.pose.local(lodge.pose.pos), {halfRun, halfRun + 45.72, 0}));
    REQUIRE(std::abs(std::remainder(lodge.pose.yaw - approach.pose.yaw, 360.)) < .001);
    const Object stop = extend(s, "mountain.stop");
    std::vector<Id> route{curl.id, hill.id, approach.id, stop.id};
    REQUIRE(s.network().links().size() == 3);
    REQUIRE(near(hill.pose.pos, curl.pose.pos));
    const auto joint = [&](int index) { return curl.pose.local(s.network().sample({route[index]}).pos); };
    REQUIRE(near(joint(1), {halfRun, -metric::jumboRadius, 10.2}));
    REQUIRE(near(joint(2), {halfRun, halfRun, 10.2}));
    REQUIRE(near(joint(3), {halfRun, halfRun + 45.72, 20.4}));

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
    const auto& end = rails().at("mountain.stop").paths.front();
    REQUIRE(restored.layout().get(lodge.id) && !restored.layout().get(lodge.id)->rail());
    REQUIRE(restored.layout().get(id));
    const auto& train = *restored.layout().get(id);
    REQUIRE(train.at.id == route.back() && std::abs(train.at.distance - end.length) < .5);
    REQUIRE(std::abs(restored.network().sample(train.at).pos.z - 20.4) < .001);
    REQUIRE(restored.network().links().size() == 3);
    REQUIRE(!restored.store(stop.id)); // The train is parked on the removable rail.

    std::reverse(route.begin(), route.end());
    REQUIRE(driveToStop(restored, id, true) == route);
    const double atStop = restored.layout().get(id)->at.distance;
    REQUIRE(atStop >= curlBuffer && atStop < curlBuffer + 1.);
}

void directRamp() {
    Sandbox s;
    s.enterBuildView({{200, 300, 100}, 0, -45, 90});
    REQUIRE(s.retrieve("alpine.ramp") && s.place());
    const Object ramp = s.layout().objects.rbegin()->second;
    REQUIRE(ramp.pose.pos.z == 0);
    const Object lodge = extend(s, "alpine.lodge");
    bareLodge(s, lodge);
    REQUIRE(near(lodge.pose.pos, ramp.pose.world({45.72, 0, 0})));
    const Object stop = extend(s, "mountain.stop");
    REQUIRE(s.network().links().size() == 1);
    Cursor train{ramp.id};
    REQUIRE(s.network().advance(train, rails().at(ramp.key).paths.front().length + 12));
    REQUIRE(train.id == stop.id && near(s.network().sample(train).pos, lodge.pose.world({12, 0, 20.4})));
    REQUIRE(s.store(stop.id));
    bareLodge(s, lodge);
    REQUIRE(s.network().links().empty());
}

void replaceSummitTrack() {
    Sandbox s;
    s.enterBuildView({{200, 300, 100}, 0, -45, 90});
    REQUIRE(s.retrieve("alpine.lodge"));
    s.press("pageup");
    REQUIRE(!s.preview().valid || s.preview().object.pose.pos.z == 0);
    s.press("home");
    REQUIRE(s.place());
    const Object lodge = s.layout().objects.rbegin()->second;
    bareLodge(s, lodge);
    const Object stop = extend(s, "mountain.stop");
    REQUIRE(near(s.network().sample({stop.id}).pos, lodge.pose.world({0, 0, 20.4})));
    REQUIRE(s.store(stop.id));
    bareLodge(s, lodge);

    const auto selectLodge = [&] {
        s.enterBuildView({lodge.pose.world({20, 8, 80}), 0, -89.5, 90});
        s.tick(0);
        REQUIRE(s.focus().id == lodge.id);
        s.press("lmb");
    };
    selectLodge();
    REQUIRE(s.retrieve("metric.standard"));
    REQUIRE(s.preview().valid && s.preview().seated);
    const Object straight = extend(s, "metric.standard");
    REQUIRE(near(s.network().sample({straight.id, 0, 12}).pos, lodge.pose.world({12, 0, 20.4})));
    REQUIRE(s.store(straight.id));
    bareLodge(s, lodge);
    selectLodge();
    REQUIRE(s.extend());
    const auto refitted = s.network().nearest(lodge.pose.world({12, 0, 20.4}), .01);
    REQUIRE(refitted && s.layout().get(refitted->id)->key == "mountain.stop");

    // Building in reverse order must fit the same ramp to an occupied summit.
    selectLodge();
    REQUIRE(s.extend(true));
    const auto approach = s.network().nearest(lodge.pose.world({-45.72, 0, 0}), .01);
    REQUIRE(approach && s.layout().get(approach->id)->key == "alpine.ramp");
    REQUIRE(s.network().links().size() == 1);
}

void cargoRun() {
    Layout layout;
    layout.objects.emplace(1, Object{1, "long", {{220, 250, 0}}});
    Object truck{2, "alpine.truck"};
    truck.at = {1, 0, 18, 1};
    layout.objects.emplace(2, truck);
    layout.objects.emplace(3, Object{3, "alpine.lodge", {{320, 300, 0}}});
    layout.objects.emplace(4, Object{4, "mountain.stop", {{320, 300, 20.4}}});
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
    REQUIRE(s.preview().valid && s.preview().seated && s.place());
    REQUIRE(s.layout().get(2)->key == "alpine.empty");
    REQUIRE(s.layout().get(3)->key == "alpine.tray");
    REQUIRE(!s.layout().get(3)->rail() && !s.network().valid({3}));
    REQUIRE(near(s.network().sample({4, 0, 12}).pos, {332, 300, 20.4}));
    const auto delivered = s.save();
    s.undo();
    REQUIRE(s.save() == before);
    s.undo(true);
    REQUIRE(s.save() == delivered);
    REQUIRE(s.load(delivered) && s.save() == delivered);
    REQUIRE(s.operate(3));
    aim(280, 280);
    REQUIRE(s.place());
    REQUIRE(s.layout().get(3)->key == "alpine.lodge");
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
    directRamp();
    replaceSummitTrack();
    cargoRun();
}
