#include "Sandbox.h"
#include <chrono>
#include <cstdlib>
#include <iostream>

using namespace play;

#define REQUIRE(...)                                                                                              \
    do {                                                                                                          \
        if (!(__VA_ARGS__)) {                                                                                     \
            std::cerr << "Failure " << __LINE__ << "  " << #__VA_ARGS__ << "\n";                                  \
            std::abort();                                                                                         \
        }                                                                                                         \
    } while (false)
namespace {
void walk(Sandbox& s, double seconds, double forward = 1, double right = 0, double up = 0) {
    for (; seconds > 0; seconds -= 1. / 60) {
        s.tick(std::min(1. / 60, seconds), {forward, right, up});
    }
}
void lookAt(Sandbox& s, Vec3 target) {
    auto c = s.camera();
    Vec3 d = target - c.pos;
    s.look(deg(std::atan2(d.y, d.x)) - c.yaw, deg(std::atan2(d.z, std::hypot(d.x, d.y))) - c.pitch);
}
Id find(const Sandbox& s, const std::string& key) {
    for (auto& [id, o] : s.layout().objects) {
        if (o.key == key && !o.stored) {
            return id;
        }
    }
    return 0;
}
void testClosetToLoop() {
    const Room room = makeRoom();
    Sandbox s(room);
    // Follow the entry sightline, then turn right toward the recessed wall.
    s.look(0, 10);
    walk(s, (room.closetX() - room.spawn.x) / 186 / std::cos(rad(room.spawnYaw)));
    REQUIRE(std::abs(s.camera().pos.x - room.closetX()) < .1);
    s.look(90 - room.spawnYaw, 0);
    walk(s, (room.shortWall() - 122 - s.camera().pos.y) / 186);
    lookAt(s, {room.closetX(), room.shortWall(), 82});
    REQUIRE(s.focus().id == -1);
    s.press("e");
    REQUIRE(s.layout().open);
    walk(s, 1.8);
    REQUIRE(s.camera().pos.y < room.shortWall()); // stair slope stops a standing player
    s.press("c");
    walk(s, .95);
    REQUIRE(s.camera().pos.y > room.shortWall() + 20);
    REQUIRE(s.camera().pos.z == 94);
    s.press("c");
    walk(s, .25, 0);
    REQUIRE(s.camera().pos.z == 94); // can't stand under the stairs
    const auto* bin = s.layout().get(find(s, "bin.track"));
    REQUIRE(bin);
    lookAt(s, bin->pose.pos + Vec3{0, 0, 22});
    REQUIRE(s.focus().id == bin->id);
    s.press("e");
    REQUIRE(s.typing());
    for (auto k : {"c", "u", "r", "v", "e", "enter"}) {
        s.press(k);
    }
    REQUIRE(s.preview().object.key == "curve");
    // Back out with a track in hand, then place it in the open floor area.
    s.look(90 - s.camera().yaw, 0);
    walk(s, 2, -1);
    s.press("c");
    walk(s, 1.4, -1);
    lookAt(s, {260, 340, 0});
    REQUIRE(s.preview().valid);
    s.press("lmb");
    REQUIRE(find(s, "curve") > 0);
    for (int i = 0; i < 7; ++i) {
        s.press("f");
    }
    REQUIRE(s.network().links().size() == 8);
    REQUIRE(!s.extend());
    s.press("4");
    REQUIRE(s.preview().valid);
    s.press("lmb");
    const Id train = find(s, "engine");
    REQUIRE(train);
    s.press("t");
    REQUIRE(s.layout().get(train)->running);
    s.press("v");
    auto before = s.camera();
    walk(s, 20, 0);
    REQUIRE((before.pos - s.camera().pos).length() > 5);
    s.press("v");
    REQUIRE(s.camera().pos.z < 18);
    s.press("v");
    auto saved = s.save();
    Sandbox restarted;
    REQUIRE(restarted.load(saved));
    REQUIRE(restarted.save() == saved);
    REQUIRE(restarted.network().links().size() == 8);
    walk(restarted, 41, 0);
    REQUIRE(restarted.layout().get(train)->running);
    REQUIRE(restarted.save() != saved);
    REQUIRE(!restarted.store(restarted.layout().get(train)->at.id));
    REQUIRE(restarted.store(train));
    Id curve = find(restarted, "curve");
    REQUIRE(restarted.store(curve));
    REQUIRE(restarted.network().links().size() == 6);
    restarted.press("z", true);
    REQUIRE(restarted.network().links().size() == 8);
    restarted.press("y", true);
    REQUIRE(restarted.network().links().size() == 6);
    auto snapshot = restarted.save();
    auto bad = snapshot;
    bad[4] = 99;
    REQUIRE(!restarted.load(bad));
    bad = snapshot;
    bad.back() = 255;
    REQUIRE(!restarted.load(bad));
    bad = snapshot;
    bad.pop_back();
    REQUIRE(!restarted.load(bad));
    REQUIRE(restarted.save() == snapshot);
}
void testFurnitureAndEditing() {
    Sandbox s;
    const Id tv = find(s, "tv");
    REQUIRE(s.store(find(s, "crate")));
    REQUIRE(s.layout().get(tv)->pose.pos.z == 0);
    s.undo();
    REQUIRE(s.layout().get(tv)->pose.pos.z == 43);
    const Id top = find(s, "bin.structures");
    REQUIRE(top && s.layout().get(top)->pose.pos.z == 34);
    const auto under = s.layout().get(top)->pose.pos - Vec3{0, 0, 34};
    Id bottom = 0;
    for (const auto& [id, o] : s.layout().objects) {
        if (o.key == "bin.misc" && (o.pose.pos - under).length() < .001) {
            bottom = id;
        }
    }
    REQUIRE(bottom && s.store(bottom));
    REQUIRE(s.layout().get(top)->pose.pos.z == 0);
    s.undo();
    Id desk = find(s, "desk");
    REQUIRE(desk && s.store(desk));
    Sandbox restarted;
    REQUIRE(restarted.load(s.save()));
    REQUIRE(!restarted.layout().get(desk));
    REQUIRE(restarted.layout().objects.at(desk).stored);
    restarted.press("l");
    restarted.press("enter");
    REQUIRE(restarted.preview().object.id == desk);
    restarted.press("b");
    walk(restarted, 1.1);
    lookAt(restarted, {310, 310, 0});
    REQUIRE(restarted.preview().valid);
    restarted.press("lmb");
    REQUIRE(restarted.layout().get(desk));
    REQUIRE(std::abs(restarted.layout().get(desk)->pose.pos.y - 310) < 2);
    s.press("b");
    walk(s, 1);
    lookAt(s, {240, 200, 0});
    s.press("g");
    s.press("2");
    const auto gridPoint = s.preview().object.pose.pos;
    REQUIRE(std::fmod(gridPoint.x, 5.) == 0 && std::fmod(gridPoint.y, 5.) == 0);
    s.press("r", false, true);
    s.press("up", false, true);
    REQUIRE(std::abs(s.preview().object.pose.pos.x - gridPoint.x - .2) < 1e-5);
    REQUIRE(s.preview().object.pose.yaw == 1);
    s.press("wheelup");
    REQUIRE((s.preview().object.pose.pos - gridPoint).length() > 1);
    s.press("home");
    s.press("pageup");
    REQUIRE(s.preview().object.pose.pos.z == metric::rise);
    s.press("pagedown");
    REQUIRE(s.place());
    Id rail = find(s, "short");
    REQUIRE(rail);
    REQUIRE(s.retrieve("short", rail));
    s.press("rmb");
    REQUIRE(s.layout().get(rail));
    s.press("rightbracket");
    REQUIRE(s.slot() == 2);
    s.press("leftbracket");
    s.press("leftbracket");
    REQUIRE(s.slot() == 9);
}

void testElevatedBuild() {
    Sandbox s;
    walk(s, 1.2);
    lookAt(s, {210, 250, 0});
    REQUIRE(s.retrieve("incline") && s.place());
    REQUIRE(s.retrieve("bridge") && s.extend());
    const auto* bridge = s.layout().get(find(s, "bridge"));
    REQUIRE(bridge && bridge->pose.pos.z == railRise);
    REQUIRE(s.retrieve("incline"));
    s.press("f", false, true);
    REQUIRE(s.network().links().size() == 2);
    REQUIRE(s.retrieve("short") && s.extend());
    const auto* flat = s.layout().get(find(s, "short"));
    REQUIRE(flat && flat->pose.pos.z == 0 && s.network().links().size() == 3);
}

void testTowerRoutes() {
    Sandbox s;
    walk(s, 1.2);
    s.press("g");
    lookAt(s, {240, 265, 0});
    s.press("7");
    REQUIRE(s.preview().object.key == "metric.tower" && s.place());
    const Object tower = *s.layout().get(find(s, "metric.tower"));
    REQUIRE(tower.pose.pos.z == 0 && !find(s, "metric.strut") && !find(s, "strut"));
    REQUIRE(!s.network().nearest({240, 265, 0}, 5));
    // The two continuous ground walls rest directly on the floor. Check the
    // train envelope through both arches and along both axes of the middle deck.
    const auto art = trackShapes(tower.key, 0);
    int walls = 0;
    for (const auto& part : art) {
        if (part.center.z < 2) {
            REQUIRE(std::abs(part.center.y) >= archHalfWidth); // No rails or ties across the floor.
        }
        if (!part.solid) {
            continue;
        }
        const double bottom = part.center.z - part.size.z / 2, top = bottom + part.size.z;
        if (bottom < trainClearance && top > railTop) {
            REQUIRE(std::abs(part.center.y) - part.size.y / 2 >= 4);
            if (bottom <= .001 && part.size.x >= 13 && top >= metric::rise - .001) {
                ++walls;
            }
        }
        if (bottom < metric::rise + trainClearance && top > metric::rise + railTop) {
            REQUIRE(std::abs(part.center.y) - part.size.y / 2 >= 4);
            REQUIRE(std::abs(part.center.x - 10) - part.size.x / 2 >= 4);
        }
        if (bottom < metric::summit + trainClearance && top > metric::summit + railTop) {
            REQUIRE(std::abs(part.center.x - towerHalfSpan) - part.size.x / 2 >= railWidth / 2);
        }
    }
    REQUIRE(walls == 2);
    // All three routes can be extended from either end through the menu.
    const auto& def = rails().at(tower.key);
    for (int i = 0; i < 3; ++i) {
        for (int end : {1, 0}) {
            lookAt(s, tower.pose.world({10, 0, 40}));
            REQUIRE(s.focus().id == tower.id);
            s.press("rmb");
            s.press(std::to_string(i + 2));
            s.press("6");
            REQUIRE(s.extend());
            const auto& placed = s.layout().objects.rbegin()->second;
            const auto& port = def.ports.at(2 * i + end);
            REQUIRE((placed.pose.pos - tower.pose.world(port.pos)).length() < .001);
            REQUIRE(std::abs(std::remainder(placed.pose.yaw - tower.pose.yaw - port.yaw, 360.)) < .001);
        }
    }
    Sandbox loaded;
    REQUIRE(s.network().links().size() == 6 && loaded.load(s.save()) && loaded.save() == s.save());

    // F can also seat a held tower under a two-strut-high exit. Clicking
    // the clock selects the through line directly beneath it.
    Sandbox high;
    walk(high, 1.2);
    lookAt(high, {240, 265, 0});
    REQUIRE(high.retrieve("metric.standard"));
    high.press("pageup");
    high.press("pageup");
    REQUIRE(high.place());
    high.press("7");
    REQUIRE(high.preview().object.key == "metric.tower" && high.extend());
    const Object top = *high.layout().get(find(high, "metric.tower"));
    REQUIRE(std::abs(top.pose.pos.z) < .001 && high.network().links().size() == 1);
    lookAt(high, top.pose.world({towerHalfSpan, 0, metric::summit + 19 * metric::verticalScale}));
    REQUIRE(high.focus().id == top.id);
    high.press("lmb");
    REQUIRE(high.extend() && high.network().links().size() == 2);
    REQUIRE(std::abs(high.layout().objects.rbegin()->second.pose.pos.z - metric::summit) < .001);
}

void testCrossingRoutes() {
    Room room = makeRoom();
    room.spawn = {160, 265, 0};
    room.spawnYaw = 0;
    for (const std::string key : {"crossing", "crossing.compact"}) {
        for (bool menu : {false, true}) {
            Sandbox s(room);
            lookAt(s, {240, 265, 0});
            REQUIRE(s.retrieve(key) && s.place());
            const Object crossing = *s.layout().get(find(s, key));
            const double half = (key == "crossing" ? longRun : shortRun) / 2;
            for (bool across : {true, false}) {
                const Vec3 arm = across ? Vec3{half, half - 2, 1} : Vec3{2 * half - 2, 0, 1};
                // The explicit menu must let us build both ways from the centre.
                lookAt(s, crossing.pose.world(menu ? Vec3{half, 0, 1} : arm));
                REQUIRE(s.focus().id == crossing.id);
                if (menu) {
                    s.press("rmb");
                    s.press(across ? "2" : "3");
                } else {
                    s.press("lmb");
                }
                REQUIRE(s.extend());
                const auto& placed = s.layout().objects.rbegin()->second;
                const Vec3 exit = across ? Vec3{half, half, 0} : Vec3{2 * half, 0, 0};
                REQUIRE((placed.pose.pos - crossing.pose.world(exit)).length() < .001);
                REQUIRE(std::abs(std::remainder(placed.pose.yaw - crossing.pose.yaw - (across ? 90. : 0.), 360.)) < .001);
            }
            REQUIRE(s.network().links().size() == 2);
        }
    }
}

void testTowerPlacement() {
    for (const auto& key : {"long", "curve"}) {
        Sandbox s;
        walk(s, 1.2);
        lookAt(s, {240, 240, 0});
        REQUIRE(s.retrieve(key));
        s.press("r");
        REQUIRE(s.place());
        const Id road = find(s, key);
        const auto original = s.layout().get(road)->pose;
        const auto& path = rails().at(key).paths.front();
        s.press("7");
        REQUIRE(s.preview().object.key == "metric.tower");
        for (double fraction : {.09, .37, .5, .82, .99}) {
            const Sample target = s.network().sample({road, 0, fraction * path.length, 1});
            lookAt(s, target.pos);
            const auto& preview = s.preview();
            REQUIRE(preview.valid && preview.alignedToTrack && preview.connections == 0);
            const auto& pose = preview.object.pose;
            REQUIRE((pose.world({towerHalfSpan, 0, 0}) - target.pos).length() < .001);
            REQUIRE((Vec3{1, 0, 0}.rotated(pose.yaw) - target.tangent).length() < .001);
        }
        s.press("pageup");
        REQUIRE(!s.preview().valid && !s.place());
        s.press("home");
        REQUIRE(s.place());
        const Id building = find(s, "metric.tower");
        REQUIRE(s.network().links().empty() && s.layout().get(building)->pose.pos.z == 0);
        REQUIRE(s.store(building));
        REQUIRE((s.layout().get(road)->pose.pos - original.pos).length() < .001);
        REQUIRE(s.layout().get(road)->pose.yaw == original.yaw);
        s.undo();
        REQUIRE(s.store(road) && s.layout().get(building));
        REQUIRE(!s.network().nearest(original.pos, 4));
    }

    // A floor joint remains intact and can be extended independently of the four-way deck.
    Sandbox s;
    walk(s, 1.2);
    lookAt(s, {235, 265, 0});
    REQUIRE(s.retrieve("short") && s.place() && s.extend());
    lookAt(s, {255, 265, 0});
    s.press("7");
    REQUIRE(s.preview().valid && s.preview().alignedToTrack && s.place());
    REQUIRE(s.network().links().size() == 1);
    const auto tower = *s.layout().get(find(s, "metric.tower"));
    REQUIRE((tower.pose.world({towerHalfSpan, 0, 0}) - Vec3{255, 265, 0}).length() < .001);
    REQUIRE(s.store(tower.id) && s.network().links().size() == 1);

    Sandbox empty;
    walk(empty, 1.2);
    lookAt(empty, {240, 265, 0});
    empty.press("7");
    REQUIRE(empty.place());
    lookAt(empty, {230, 265, 0});
    REQUIRE(empty.retrieve("short") && empty.preview().object.pose.pos.z == 0 && empty.place());
    REQUIRE(empty.network().links().empty());
}

void testAimAtRaisedTrack(const std::string& towerKey) {
    for (double yaw : {0., 37.}) {
        Sandbox s;
        const Pose tower{{230, 265, 0}, yaw};
        Layout layout;
        layout.objects.emplace(1, Object{1, towerKey, tower});
        layout.objects.emplace(2, Object{2, "long", {tower.world({-10, 0, 0}), yaw}});
        REQUIRE(s.load(encodeLayout(layout, layout.network())));
        walk(s, 1.2);
        s.press("g");
        int index = 0;
        for (const auto& port : rails().at(towerKey).ports) {
            const Vec3 socket = tower.world(port.pos);
            lookAt(s, socket + Vec3{0, 0, 1});
            s.press(index % 2 ? "3" : "2");
            REQUIRE(s.preview().valid && s.preview().connections == 1);
            REQUIRE((s.preview().object.pose.pos - socket).length() < .001);
            s.press("lmb");
            const auto& links = s.network().links();
            REQUIRE(std::any_of(links.begin(), links.end(), [&](const Link& l) {
                return l.a == 1 && l.portA == index && l.b == s.layout().next - 1;
            }));
            ++index;
        }
        REQUIRE(s.network().links().size() == 6);
        REQUIRE(!find(s, "strut") && !find(s, "support") && !find(s, "metric.strut") &&
                !find(s, "metric.support"));
        const auto& last = s.layout().objects.rbegin()->second;
        const auto next = last.pose.world(rails().at(last.key).ports[1].pos);
        lookAt(s, next);
        s.press("2");
        REQUIRE((s.preview().object.pose.pos - next).length() < .001 && s.place());
        REQUIRE(s.network().links().size() == 7);
        Sandbox loaded;
        REQUIRE(loaded.load(s.save()) && loaded.save() == s.save());
    }
}

void testHillAndTurnoutPieces() {
    Sandbox s;
    walk(s, 1.2);
    s.press("g");
    lookAt(s, {220, 250, 0});
    REQUIRE(s.operate(find(s, "bin.track")));
    for (auto k : {"h", "a", "l", "f", "enter"}) {
        s.press(k);
    }
    REQUIRE(s.preview().object.key == "half" && s.place());
    s.press("6");
    REQUIRE(s.extend());
    REQUIRE(s.retrieve("incline") && s.extend());
    REQUIRE(s.operate(find(s, "bin.structures")));
    for (auto k : {"h", "i", "l", "l", "space", "s", "t", "r", "enter"}) {
        s.press(k);
    }
    REQUIRE(s.preview().object.key == "hill.straight" && s.extend());
    const auto* hill = s.layout().get(find(s, "hill.straight"));
    REQUIRE(hill && std::abs(hill->pose.pos.z) < .001);
    REQUIRE(s.retrieve("incline") && s.extend(true));
    REQUIRE(s.network().links().size() == 4);
    const auto& descent = s.layout().objects.rbegin()->second;
    REQUIRE((descent.pose.pos - Vec3{340, 250, 0}).length() < .001);
    // Choose the lower track from above, with no need to aim through the arch.
    lookAt(s, hill->pose.world({10, 0, 12}));
    REQUIRE(s.focus().id == hill->id);
    s.press("rmb");
    s.press("2");
    s.press("6");
    REQUIRE(s.extend());
    REQUIRE(s.network().links().size() == 5);
    REQUIRE(s.layout().objects.rbegin()->second.pose.pos.z == 0);
    Sandbox fresh;
    REQUIRE(fresh.load(s.save()) && fresh.save() == s.save());
    fresh.press("7");
    REQUIRE(fresh.preview().object.key == "tower");
    fresh.press("2");
    fresh.press("pageup");
    REQUIRE(fresh.preview().object.pose.pos.z == railRise);
}

void testStrutJointPreview() {
    Sandbox build;
    walk(build, 1.2);
    lookAt(build, {218, 243, 0});
    REQUIRE(build.retrieve("incline"));
    build.press("r");
    REQUIRE(build.place());
    build.press("1");
    build.press("f");
    const Pose crest = build.layout().objects.rbegin()->second.pose;
    build.press("f");
    const Pose bend = build.layout().objects.rbegin()->second.pose;
    REQUIRE(build.network().links().size() == 2);

    // Even after a restart, a joined end is a strut target. The highlight
    // belongs on the deck and the feet below it, independent of the grid.
    Sandbox s;
    REQUIRE(s.load(build.save()));
    walk(s, 1.2);
    s.press("g");
    lookAt(s, bend.world({1, -railWidth / 2 - 1, 3}));
    s.press("8");
    const auto& p = s.preview();
    REQUIRE(p.valid && p.seated && p.joint && (p.joint->pos - bend.pos).length() < .001);
    REQUIRE(std::abs(std::remainder(p.joint->yaw - bend.yaw, 180.)) < .001);
    REQUIRE((p.object.pose.world({0, 0, railRise}) - bend.pos).length() < .001);
    s.press("m");
    REQUIRE(!p.seated && !p.joint);
    s.press("m");
    REQUIRE(p.joint && s.place());
    REQUIRE(!p.joint);
    const auto placed = s.save();
    REQUIRE(s.retrieve("strut", find(s, "strut")));
    lookAt(s, {180, 320, 0});
    REQUIRE(!p.joint);
    lookAt(s, crest.world({0, 0, bedTop}));
    REQUIRE(p.joint && (p.joint->pos - crest.pos).length() < .001);
    REQUIRE(s.place() && s.network().links().size() == 2);
    s.undo();
    REQUIRE(s.save() == placed);
}

void testSummitStruts() {
    const auto setup = [](Sandbox& s, double z, bool obstructed = false) {
        Layout layout;
        layout.objects.emplace(1, Object{1, "long", {{220, 300, z}}});
        layout.objects.emplace(2, Object{2, "long", {{260, 300, z}}});
        if (obstructed) {
            layout.objects.emplace(3, Object{3, "long", {{240, 300, 0}}});
        }
        layout.next = int(layout.objects.size()) + 1;
        REQUIRE(s.load(encodeLayout(layout, layout.network())));
        s.enterBuildView({{200, 300, z + 61}, 0, -45, 90});
        s.press("8");
        REQUIRE(s.preview().joint && (s.preview().joint->pos - Vec3{260, 300, z}).length() < .001);
    };
    Sandbox s;
    setup(s, mountainRise);
    const auto original = s.save();
    const auto& p = s.preview();
    REQUIRE(p.valid && p.platform && p.object.key == "metric.strut");
    REQUIRE((p.object.pose.pos - Vec3{260, 300, metric::plinth}).length() < .001);
    const auto frame = s.frame(16. / 9);
    REQUIRE(std::count_if(frame.parts.begin(), frame.parts.end(), [](auto& part) { return part.id == -2; }) == 2);
    s.press("m");
    REQUIRE(!p.joint && !p.platform && p.object.key == "strut");
    s.press("m");
    REQUIRE(p.platform);
    s.press("escape");
    REQUIRE(s.save() == original);
    s.press("8");
    REQUIRE(s.place() && find(s, "metric.plinth.gray") && find(s, "metric.strut"));
    const auto first = s.save();
    s.undo();
    REQUIRE(s.save() == original);
    s.undo(true);
    REQUIRE(s.save() == first);
    s.press("8");
    REQUIRE(p.valid && !p.platform && p.object.key == "metric.strut");
    REQUIRE(s.place() && s.extend());
    REQUIRE(s.layout().objects.size() == 6);
    const auto& top = s.layout().objects.rbegin()->second;
    REQUIRE((top.pose.world({0, 0, metric::rise}) - Vec3{260, 300, mountainRise}).length() < .001);
    Sandbox reloaded;
    REQUIRE(reloaded.load(s.save()) && reloaded.save() == s.save());
    REQUIRE(reloaded.network().links().size() == 1);

    // The divider chooses the foot from the strut being placed. A manually
    // placed foot chooses the same style in reverse when stacking with F.
    std::set<unsigned> baseColors;
    for (const auto& [plinth, strut] :
         {std::pair{"metric.plinth", "metric.support"}, std::pair{"metric.plinth.gray", "metric.strut"}}) {
        Sandbox matched;
        setup(matched, mountainRise);
        REQUIRE(matched.retrieve(strut) && matched.preview().platform);
        const auto preview = matched.frame(1.6);
        const auto* base = preview.parts[preview.parts.size() - 2].shapes;
        baseColors.insert(base->front().color);
        REQUIRE(matched.place() && find(matched, plinth) && find(matched, strut));
        matched.undo();
        REQUIRE(matched.retrieve(plinth) && !matched.preview().platform);
        REQUIRE(matched.frame(1.6).parts.back().shapes == base);
        REQUIRE(matched.place() && matched.extend() && matched.extend() && matched.extend());
        REQUIRE(matched.layout().objects.size() == 6);
        const auto& last = matched.layout().objects.rbegin()->second;
        REQUIRE(last.key == strut && std::abs(last.pose.pos.z + levelHeight(last.key) - mountainRise) < .001);
    }
    REQUIRE(baseColors.size() == 2);

    Sandbox blocked;
    setup(blocked, mountainRise, true);
    REQUIRE(blocked.preview().platform && !blocked.preview().valid && !blocked.place());
    REQUIRE(blocked.layout().objects.size() == 3);
    for (double z : {metric::summit, 2 * railRise, 3 * metric::rise}) {
        Sandbox normal;
        setup(normal, z);
        REQUIRE(!normal.preview().platform && normal.place());
        REQUIRE(!find(normal, "metric.plinth.gray") && normal.layout().objects.size() == 3);
    }
}

void testStrutsAndBridges() {
    Sandbox s;
    walk(s, 1.2);
    s.press("g");
    lookAt(s, {230, 250, 0});
    REQUIRE(s.retrieve("incline") && s.place());
    REQUIRE(s.retrieve("incline") && s.extend());
    for (auto key : {"9", "0"}) {
        s.press(key);
        REQUIRE(s.extend());
    }
    REQUIRE(find(s, "bridge.red") && find(s, "bridge.blue"));
    REQUIRE(s.network().links().size() == 3);
    lookAt(s, {269, 251, 13});
    s.press("8");
    REQUIRE(s.preview().object.key == "strut" && s.preview().valid);
    REQUIRE((s.preview().object.pose.pos - Vec3{270, 250, 0}).length() < .001);
    REQUIRE(s.place());
    // An open trestle can surround a track on the intermediate storey.
    REQUIRE(s.extend());
    REQUIRE(s.layout().objects.rbegin()->second.pose.pos.z == railRise);
    lookAt(s, {310, 250, 25});
    s.press("8");
    REQUIRE(s.place());
    s.press("f");
    const auto& top = s.layout().objects.rbegin()->second;
    REQUIRE((top.pose.pos - Vec3{310, 250, railRise}).length() < .001);
    for (int x : {316, 330, 344, 356, 370, 384}) {
        // The outer pairs already include the upper course of piers.
        const int courses = x == 330 || x == 370 ? 2 : 1;
        for (int level = 0; level < courses; ++level) {
            lookAt(s, {double(x), 250, 25});
            s.press("8");
            REQUIRE((s.preview().object.pose.pos - Vec3{double(x), 250, level * railRise}).length() < .001);
            REQUIRE(s.place());
        }
        if (courses == 1) {
            REQUIRE(!s.extend()); // No duplicate on top of an integral bridge pier.
        }
    }
    // Repeat from an empty patch of floor, then remove the bottom section.
    lookAt(s, {260, 310, 0});
    s.press("8");
    REQUIRE(s.place());
    const Id bottom = s.layout().objects.rbegin()->first;
    REQUIRE(s.extend() && s.extend());
    const Id highest = s.layout().objects.rbegin()->first;
    REQUIRE(s.layout().get(highest)->pose.pos.z == 2 * railRise);
    REQUIRE(s.store(bottom));
    REQUIRE(s.layout().get(highest)->pose.pos.z == railRise);
    s.undo();
    REQUIRE(s.layout().get(highest)->pose.pos.z == 2 * railRise);
    Sandbox loaded;
    REQUIRE(loaded.load(s.save()) && loaded.save() == s.save());
    REQUIRE(loaded.network().links().size() == 3);
}

void testBridgeOnTrestles() {
    for (const std::string key :
         {"bridge", "bridge.red", "bridge.blue", "metric.bridge", "metric.bridge.red", "metric.bridge.blue"}) {
        const double rise = levelHeight(key);
        const std::string strut = rise == metric::rise ? "metric.strut" : "strut";
        Sandbox s;
        walk(s, 1.2);
        lookAt(s, {245, 265, 0});
        if (key == "metric.bridge.red") {
            s.press("9");
        } else {
            REQUIRE(s.retrieve(key));
        }
        REQUIRE(s.preview().object.key == key && s.preview().valid && s.preview().object.pose.pos.z == rise);
        auto countFeet = [](const Shapes& shapes, double base) {
            int feet = 0;
            for (const auto& shape : shapes) {
                if (shape.solid && std::abs(shape.center.z - shape.size.z / 2 - base) < .001) {
                    REQUIRE(shape.size.x == shape.size.y && shape.size.x < 4);
                    REQUIRE(std::abs(shape.center.y) - shape.size.y / 2 > railWidth / 2);
                    ++feet;
                }
            }
            return feet;
        };
        REQUIRE(countFeet(*s.frame(1.6).parts.back().shapes, -rise) == 4);
        REQUIRE(s.place() && !find(s, strut));
        REQUIRE(countFeet(*s.frame(1.6).parts.back().shapes, -rise) == 4);
        // A pre-existing loose support replaces just that pair of feet.
        Layout old = s.layout();
        const Pose span = old.get(find(s, key))->pose;
        const auto x = bridgeBearings(key, 40).front();
        const Id loose = old.next++;
        old.objects.emplace(loose, Object{loose, strut, {span.world({x, 0, -rise}), span.yaw}});
        Sandbox legacy;
        REQUIRE(legacy.load(encodeLayout(old, old.network())));
        const auto frame = legacy.frame(1.6);
        REQUIRE(countFeet(*frame.parts[frame.parts.size() - 2].shapes, -rise) == 2);
        REQUIRE(legacy.store(loose));
        REQUIRE(countFeet(*legacy.frame(1.6).parts.back().shapes, -rise) == 4);
        s.undo();
        REQUIRE(s.retrieve(strut));
        s.press("r");
        REQUIRE(s.place());
        REQUIRE(countFeet(*s.frame(1.6).parts.back().shapes, 0) == 2);
        const auto first = *s.layout().get(find(s, strut));
        lookAt(s, first.pose.world({0, 0, rise}));
        REQUIRE(s.retrieve(key) && s.preview().valid && s.place());
        const auto bridge = *s.layout().get(find(s, key));
        const auto bearings = bridgeBearings(key, 40);
        REQUIRE(bridge.pose.pos.z == 2 * rise && bridge.pose.yaw == first.pose.yaw);
        REQUIRE((bridge.pose.world({bearings[0], 0, -2 * rise}) - first.pose.pos).length() < .001);
        lookAt(s, bridge.pose.world({bearings[1], columnOffset, -rise}));
        REQUIRE(s.retrieve(strut));
        REQUIRE(s.preview().valid && s.place());
        const Object& second = s.layout().objects.rbegin()->second;
        REQUIRE((bridge.pose.world({bearings[1], 0, -2 * rise}) - second.pose.pos).length() < .001);
        REQUIRE(second.pose.yaw == first.pose.yaw);
        REQUIRE(!s.extend());
        REQUIRE(s.store(first.id));
        REQUIRE(s.layout().get(bridge.id)->pose.pos.z == 2 * rise);
        s.undo();
        Sandbox loaded;
        REQUIRE(loaded.load(s.save()) && loaded.save() == s.save());
        REQUIRE(loaded.store(bridge.id) && loaded.layout().get(first.id) && loaded.layout().get(second.id));
    }
    Sandbox stacked;
    walk(stacked, 1.2);
    lookAt(stacked, {245, 265, 0});
    stacked.press("8");
    REQUIRE(stacked.preview().object.key == "metric.strut" && stacked.place() && stacked.extend());
    const auto seat = stacked.layout().objects.rbegin()->second.pose.world({0, 0, metric::rise});
    stacked.press("0");
    REQUIRE(stacked.preview().object.key == "metric.bridge.blue" && stacked.extend(true));
    const auto& high = stacked.layout().get(find(stacked, "metric.bridge.blue"))->pose;
    REQUIRE(std::abs(high.pos.z - 3 * metric::rise) < .001 && std::abs(high.yaw) == 180);
    REQUIRE((high.world({suspensionInset, 0, -metric::rise}) - seat).length() < .001);
}

void testOpenStrutPassage() {
    for (const auto& key : {"metric.strut", "metric.support"}) {
        Sandbox parts;
        REQUIRE(parts.retrieve(key));
        for (const auto& shape : *parts.frame(1.6).parts.back().shapes) {
            if (shape.solid && shape.center.z - shape.size.z / 2 < trainClearance) {
                REQUIRE(std::abs(shape.center.y) - shape.size.y / 2 > railWidth / 2);
            }
        }
        // The lower line runs at right angles to the raised joint. Try
        // both construction orders, then drive a train between the posts.
        for (bool lowerFirst : {false, true}) {
            Sandbox s;
            walk(s, 1.2);
            const Vec3 joint{245, 260, 0};
            auto lower = [&] {
                lookAt(s, joint - Vec3{0, 20, 0});
                REQUIRE(s.retrieve("long"));
                for (int turn = 0; turn < 6; ++turn) {
                    s.press("r");
                }
                REQUIRE(s.place());
            };
            if (lowerFirst) {
                lower();
            }
            lookAt(s, joint - Vec3{20, 0, 0});
            s.press("2");
            s.press("pageup");
            REQUIRE(s.place() && s.extend());
            lookAt(s, joint + Vec3{0, 0, metric::rise});
            REQUIRE(s.retrieve(key) && s.place());
            const Id support = find(s, key);
            if (!lowerFirst) {
                lower();
            }
            const Pose arch = s.layout().get(support)->pose;
            REQUIRE((arch.pos - joint).length() < .001);
            REQUIRE(std::abs(std::cos(rad(arch.yaw))) < .001);
            REQUIRE(s.network().links().size() == 1);
            lookAt(s, joint - Vec3{0, 15, 0});
            REQUIRE(s.retrieve("engine") && s.place());
            const Id engine = find(s, "engine");
            REQUIRE(s.operate(engine));
            walk(s, .95, 0);
            const auto& motor = *s.layout().get(engine);
            REQUIRE(motor.running && s.network().sample(motor.at).pos.y > joint.y + 8);
            REQUIRE(s.store(support) && s.network().links().size() == 1);
            REQUIRE(s.layout().get(engine)->running);
        }
    }
}

void testLargeRoom() {
    Layout state;
    for (int row = 0; row < 25; ++row) {
        for (int col = 0; col < 20; ++col) {
            const Id id = state.next++;
            state.objects.emplace(id, Object{id, "short", {{60. + 20 * col, 25. + 20 * row, 0}, 0}});
        }
    }
    Sandbox s;
    REQUIRE(s.load(encodeLayout(state, state.network())));
    REQUIRE(s.network().links().size() == 475);
    s.press("b");
    walk(s, 1.);
    s.press("1");
    const auto begin = std::chrono::steady_clock::now();
    for (int i = 0; i < 240; ++i) {
        s.look(.1, i < 120 ? -.4 : .4);
        s.tick(1. / 60);
        auto frame = s.frame(16. / 9);
        REQUIRE(frame.parts.size() == 503);
    }
    auto elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin);
    std::cout << "500 tracks, CPU tick + aim + preview + frame (no rendering): " << elapsed.count() / 240
              << " ms/frame\n";
}
void testHillsAndGuardrails() {
    for (const auto& hill : {"hill.curve", "hill.straight"}) {
        Sandbox s;
        walk(s, 1.2);
        lookAt(s, {240, 280, 0});
        REQUIRE(s.retrieve("incline.right") && s.place());
        REQUIRE(s.retrieve(hill) && s.extend());
        const auto& placed = *s.layout().get(find(s, hill));
        REQUIRE(std::abs(placed.pose.pos.z) < .001);
        REQUIRE(s.retrieve("incline.left") && s.extend(true));
        REQUIRE(s.network().links().size() == 2);
        REQUIRE(std::abs(s.layout().get(find(s, "incline.left"))->pose.pos.z) < .001);
    }
    for (const auto& key : {"half", "short", "long", "curve"}) {
        Sandbox s;
        walk(s, 1.2);
        lookAt(s, {240, 270, 0});
        REQUIRE(s.retrieve(key));
        const auto floorCount = s.frame(1.6).parts.back().shapes->size();
        s.press("pageup");
        const auto raisedCount = s.frame(1.6).parts.back().shapes->size();
        REQUIRE(raisedCount > floorCount && s.place());
        REQUIRE(s.frame(1.6).parts.back().shapes->size() == raisedCount);
        Sandbox fresh;
        REQUIRE(fresh.load(s.save()));
        REQUIRE(fresh.frame(1.6).parts.back().shapes->size() == raisedCount);
        REQUIRE(s.retrieve(key, find(s, key)) && s.place());
        REQUIRE(s.frame(1.6).parts.back().shapes->size() == floorCount);
    }
}

void testMountain() {
    Sandbox s;
    walk(s, 1.2);
    lookAt(s, {240, 260, 0});
    REQUIRE(s.operate(find(s, "bin.structures")));
    for (auto k : {"m", "o", "u", "n", "t", "space", "i", "n", "c", "enter"}) {
        s.press(k);
    }
    REQUIRE(s.preview().object.key == "incline.mountain" && s.place());
    REQUIRE(s.extend());
    const Object base = s.layout().objects.rbegin()->second;
    REQUIRE(base.key == "mountain.peak" && !base.rail() && base.pose.pos.z == 0);
    REQUIRE(s.network().links().empty() && !s.network().valid({base.id}));
    REQUIRE(s.extend());
    const Id stop = find(s, "mountain.buffer");
    REQUIRE(stop && s.network().links().size() == 1);
    REQUIRE((s.network().sample({stop}).pos - base.pose.world({16, 0, mountainRise})).length() < .001);
    s.press("4");
    REQUIRE(s.place());
    const Id motor = find(s, "engine");
    s.press("t");
    // Torque limits the climb. Measure both trips to their end stops instead
    // of assuming they take the same time and distance per frame.
    auto untilStopped = [&] {
        int frames = 0;
        bool passedFirstLevel = false;
        const Id ramp = find(s, "incline.mountain");
        while (s.layout().get(motor)->running) {
            REQUIRE(frames < 900);
            s.tick(1. / 60);
            const auto at = s.layout().get(motor)->at;
            passedFirstLevel |= at.id == ramp && s.network().sample(at).pos.z > railRise;
            ++frames;
        }
        REQUIRE(passedFirstLevel);
        return frames;
    };
    const int uphill = untilStopped();
    REQUIRE(s.layout().get(motor)->at.id == stop);
    REQUIRE(std::abs(s.network().sample(s.layout().get(motor)->at).pos.z - mountainRise) < .001);
    s.press("x");
    s.press("t");
    const int downhill = untilStopped();
    REQUIRE(downhill > 0 && downhill < uphill);
    REQUIRE(s.layout().get(motor)->at.id == find(s, "incline.mountain"));
    REQUIRE(s.layout().get(motor)->at.distance < .75);
}

// Aiming at the top of a rotated ramp must put the foot of the mountain
// in the same place as extending from the hill with F.
void testAimMountain() {
    Layout layout;
    const Pose foot{{227, 287, metric::rise}, 37};
    layout.objects.emplace(1, Object{1, "alpine.ridge", foot});
    layout.next = 2;
    Sandbox s;
    REQUIRE(s.load(encodeLayout(layout, layout.network())));
    const auto crest = foot.world({61.72, 0, 25.8});
    s.enterBuildView({crest + Vec3{0, 0, 70}, foot.yaw, -89.5, 90});
    REQUIRE(s.retrieve("mountain.peak") && s.preview().valid && s.preview().seated);
    REQUIRE((summitPose(s.preview().object).pos - crest).length() < .001);
    REQUIRE(s.place());
    const auto& mountain = *s.layout().get(2);
    REQUIRE((mountain.pose.pos - foot.world({45.72, 0, -metric::rise})).length() < .001);
    REQUIRE(s.retrieve("stop") && s.preview().valid && s.preview().connections == 1);
    REQUIRE((s.preview().object.pose.pos - crest).length() < .001);
    REQUIRE(s.place());
    // The scenery travels with the line even though it owns no graph port.
    s.enterBuildView({foot.world({25, 0, 75}), foot.yaw, -89.5, 90});
    s.press("lmb", true, true);
    REQUIRE(s.selection() == std::set<Id>{1, 2, 3});
}

void testBareMountain() {
    for (const std::string key : {"mountain.base", "alpine.lodge"}) {
        Sandbox s;
        walk(s, 1.2);
        lookAt(s, {260, 340, 0});
        REQUIRE(s.retrieve(key));
        s.press("pageup");
        REQUIRE(!s.preview().valid && !s.place());
        s.press("home");
        REQUIRE(s.place());
        const Object base = s.layout().objects.rbegin()->second;
        REQUIRE(!base.rail() && base.pose.pos.z == 0);
        const double height = key == "mountain.base" ? mountainRise : metric::summit;
        REQUIRE(!s.network().nearest(base.pose.world({12, 0, height}), .01));
        const auto bare = s.save();
        REQUIRE(s.retrieve("long") && s.extend());
        const Id rail = find(s, "long");
        REQUIRE(rail && !find(s, "mountain.stop"));
        REQUIRE((s.network().sample({rail, 0, 25}).pos - base.pose.world({25, 0, height})).length() < .001);
        s.undo();
        REQUIRE(s.save() == bare);
    }

    Sandbox s;
    walk(s, 1.2);
    lookAt(s, {225, 285, 0});
    REQUIRE(s.retrieve("mountain.ramp") && s.place() && s.extend());
    const Object base = s.layout().objects.rbegin()->second;
    REQUIRE(base.key == "mountain.base" && !base.rail());
    REQUIRE(s.retrieve("long") && s.extend());
    REQUIRE(s.network().links().size() == 1);
    Cursor train{find(s, "mountain.ramp")};
    REQUIRE(s.network().advance(train, rails().at("mountain.ramp").paths.front().length + 25));
    REQUIRE(train.id == find(s, "long"));
    REQUIRE((s.network().sample(train).pos - base.pose.world({25, 0, mountainRise})).length() < .001);
}

void testLegacyMountain() {
    // Both historic curve radii must reload with the train still on the integrated track.
    for (const auto& key : {"incline.mountain", "legacy.incline.mountain"}) {
        Layout saved;
        const Pose origin{{240, 260, 0}, 0};
        const Vec3 socket = origin.world(rails().at(key).ports.at(1).pos);
        const Pose base{{socket.x, socket.y, 0}, 180};
        saved.objects.emplace(1, Object{1, key, origin});
        saved.objects.emplace(2, Object{2, "mountain", base});
        Object train{3, "engine"};
        train.at = {2, 0, 12, -1};
        saved.objects.emplace(3, train);
        Sandbox s;
        REQUIRE(s.load(encodeLayout(saved, saved.network())));
        REQUIRE(s.network().links().size() == 1 && s.layout().get(2)->key == "mountain");
        Cursor cursor = s.layout().get(3)->at;
        REQUIRE((s.network().sample(cursor).pos - base.world({12, 0, mountainRise})).length() < .001);
        REQUIRE(s.network().advance(cursor, 20) && cursor.id == 1);
        const auto integrated = s.save();
        REQUIRE(s.releaseSummit(2));
        REQUIRE(find(s, "mountain.base") && find(s, "mountain.stop") == 2);
        const auto split = s.save();
        s.undo();
        REQUIRE(s.save() == integrated);
        REQUIRE(s.load(split) && s.network().links().size() == 1);
        const auto& restored = s.layout().get(3)->at;
        REQUIRE(restored.id == find(s, "mountain.stop") && restored.facing == -1);
        REQUIRE((s.network().sample(restored).pos - base.world({12, 0, mountainRise})).length() < .001);
    }
}
} // namespace

int main() {
    testClosetToLoop();
    testFurnitureAndEditing();
    testElevatedBuild();
    testTowerRoutes();
    testCrossingRoutes();
    testTowerPlacement();
    testAimAtRaisedTrack("tower");
    testAimAtRaisedTrack("metric.tower");
    testHillAndTurnoutPieces();
    testStrutJointPreview();
    testSummitStruts();
    testStrutsAndBridges();
    testBridgeOnTrestles();
    testOpenStrutPassage();
    testHillsAndGuardrails();
    testMountain();
    testAimMountain();
    testBareMountain();
    testLegacyMountain();
    testLargeRoom();
    std::cout << "Playroom integration tests passed\n";
}
