#include "Sandbox.h"

#include <cstdlib>
#include <iostream>

namespace {
using namespace play;

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "RoomTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define REQUIRE(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)

void move(Sandbox& s, double seconds, Motion motion = {}) {
    for (; seconds > 0; seconds -= 1. / 60) {
        s.tick(std::min(seconds, 1. / 60), motion);
    }
}

void aim(Sandbox& s, Vec3 target) {
    const auto eye = s.camera();
    const Vec3 d = target - eye.pos;
    s.look(deg(std::atan2(d.y, d.x)) - eye.yaw, deg(std::atan2(d.z, std::hypot(d.x, d.y))) - eye.pitch);
}

void testDoorAndTote(Room room) {
    const double x = room.closetX(), y = room.shortWall();
    room.spawn = {x, y - 150, 0};
    room.spawnYaw = 90;
    Sandbox s(room);
    move(s, 1., {1});
    // The player's head meets the incline before reaching the door frame.
    const double standingLimit = y - (174 - room.closetHeight) / room.slopeTangent() - 21;
    REQUIRE(std::abs(s.camera().pos.y - standingLimit) < 5);
    s.press("c");
    move(s, 1., {1});
    REQUIRE(s.camera().pos.y > standingLimit + 5 && s.camera().pos.y < y);
    aim(s, {x, y, 75});
    REQUIRE(s.focus().id == -1);
    s.press("e");
    move(s, 1.7);
    REQUIRE(s.layout().open);
    move(s, .85, {1});
    REQUIRE(s.camera().pos.y > y + 35);
    s.press("c");
    move(s, .25);
    REQUIRE(s.camera().pos.z == 94);

    // Take the train tote out through the doorway and browse it in the room.
    aim(s, {x, y + room.closetDepth - 53, 22});
    const Id bin = s.focus().id;
    REQUIRE(s.layout().get(bin) && s.layout().get(bin)->key == "bin.trains");
    const Vec3 start = s.layout().get(bin)->pose.pos;
    s.press("rmb");
    s.press("2");
    REQUIRE(s.preview().object.id == bin);
    move(s, 2.2, {-1});
    s.press("c");
    move(s, .25);
    REQUIRE(s.camera().pos.z == 159);
    const Vec3 drop{x + 100, y - 150, 0};
    aim(s, drop);
    REQUIRE(s.place());
    REQUIRE((s.layout().get(bin)->pose.pos - drop).length() < 1);
    aim(s, drop + Vec3{0, 0, 22});
    s.press("e");
    REQUIRE(s.typing());
    s.press("escape");
    s.undo();
    REQUIRE((s.layout().get(bin)->pose.pos - start).length() < .001);
    REQUIRE(s.operate(-1));
    move(s, 1.7);
    aim(s, {x, y, 75});
    REQUIRE(!s.layout().open && s.focus().id == -1);
}

void testDoorWhileFlying(Room room) {
    const double wall = room.shortWall();
    room.spawn = {room.closetX(), wall - 90, 0};
    room.spawnYaw = 90;
    Sandbox s(room);
    REQUIRE(s.operate(-1));
    s.press("c");
    move(s, 1.7);
    s.press("b");
    move(s, 100. / 218., {1});
    REQUIRE(std::abs(s.camera().pos.y - wall - 10) < .1);
    REQUIRE(s.operate(-1));
    move(s, 1.7);
    REQUIRE(s.frame(1.).parts[1].pose.yaw > 0);
    move(s, .6, {-1});
    REQUIRE(s.camera().pos.y < wall - 95);
    REQUIRE(s.frame(1.).parts[1].pose.yaw == 0);
    move(s, 1., {1});
    REQUIRE(s.camera().pos.y < wall + 10);
}

void testFurniture(const Room& room) {
    Sandbox s(room);
    const auto fresh = s.save();
    REQUIRE(s.load(fresh) && s.save() == fresh);
    const auto objects = s.layout().objects;
    for (const auto& [id, original] : objects) {
        REQUIRE(original.key != "chair" && original.key != "floorlamp");
        if (original.key == "bear") {
            continue;
        }
        REQUIRE(s.store(id));
        REQUIRE(!s.layout().get(id));
        s.undo();
        REQUIRE(s.save() == fresh);
    }
    const auto& tv = objects.at(5);
    REQUIRE(tv.pose.pos.x > room.recessDepth && tv.pose.pos.x < room.recessDepth + 90);
    REQUIRE(tv.pose.pos.y > room.width - room.ledgeDepth - 90 && tv.pose.pos.y < room.width - room.ledgeDepth);
    REQUIRE((tv.pose.pos - objects.at(4).pose.pos - Vec3{0, 0, 43}).length() < .001);
    REQUIRE(objects.at(1).pose.pos.y < 45 && objects.at(2).pose.pos.x < objects.at(1).pose.pos.x);
}

void testTableLamp(Room room) {
    const auto desk = room.objects.front().pose;
    room.spawn = desk.world({0, 190, 0});
    Sandbox s(room);
    const Vec3 original = desk.world(Room::deskLamp);
    aim(s, original + Vec3{0, 0, 38});
    const Id lamp = s.focus().id;
    REQUIRE(s.layout().get(lamp) && s.layout().get(lamp)->key == "desk.lamp");
    REQUIRE(s.store(1));
    REQUIRE(s.layout().get(lamp) && s.layout().get(lamp)->pose.pos.z == 0);
    s.undo();
    REQUIRE((s.layout().get(lamp)->pose.pos - original).length() < .001);

    s.press("e");
    REQUIRE(s.preview().object.id == lamp);
    const Vec3 floorSpot = desk.world({82, 120, 0});
    aim(s, floorSpot);
    REQUIRE(s.place());
    REQUIRE((s.layout().get(lamp)->pose.pos - floorSpot).length() < .01);
    REQUIRE(s.layout().get(1) && (s.layout().get(1)->pose.pos - desk.pos).length() < .001);
    REQUIRE(s.store(lamp));
    const auto stored = s.save();
    REQUIRE(s.load(stored) && s.save() == stored && !s.layout().get(lamp));
    s.press("l");
    s.press("enter");
    REQUIRE(s.preview().object.id == lamp);
    aim(s, original);
    REQUIRE(s.focus().id == 1 && s.place());
    REQUIRE((s.layout().get(lamp)->pose.pos - original).length() < .01);
    s.press("tab");
    for (char letter : std::string("jade")) {
        s.press(std::string(1, letter));
    }
    s.press("enter");
    REQUIRE(s.preview().object.key == "desk.lamp");
    aim(s, floorSpot);
    REQUIRE(s.place());
    REQUIRE(s.layout().objects.rbegin()->second.key == "desk.lamp");
    REQUIRE(s.layout().objects.rbegin()->first != lamp);
}

void testLedge(Room room) {
    const Vec3 middle{(room.depth + room.recessDepth) / 2, room.width - room.ledgeDepth / 2, room.ledgeHeight()};
    room.spawn = {middle.x, middle.y - 125, 0};
    room.spawnYaw = 90;
    Sandbox s(room);
    aim(s, middle + Vec3{0, 0, 6});
    const Id phone = s.focus().id;
    REQUIRE(s.layout().get(phone) && s.layout().get(phone)->key == "phone");
    REQUIRE((s.layout().get(phone)->pose.pos - middle).length() < .01);
    s.press("e");
    REQUIRE(s.preview().object.id == phone);

    // Aim at the timber itself, without raising the piece by hand.
    const Vec3 side = middle + Vec3{62, 0, 0};
    aim(s, side);
    REQUIRE(s.focus().shelf && s.preview().valid);
    REQUIRE((s.preview().object.pose.pos - side).length() < .01);
    s.press("pagedown");
    REQUIRE(!s.preview().valid && !s.place());
    s.press("home");
    REQUIRE(s.place());
    REQUIRE((s.layout().get(phone)->pose.pos - side).length() < .01);
    const auto moved = s.save();
    s.undo();
    REQUIRE((s.layout().get(phone)->pose.pos - middle).length() < .01);
    REQUIRE(s.load(moved) && s.save() == moved);

    // Removing the lower strut leaves its neighbour resting on the shelf.
    aim(s, middle);
    REQUIRE(s.retrieve("strut") && s.place());
    const Id lower = s.layout().objects.rbegin()->first;
    REQUIRE(s.extend());
    const Id upper = s.layout().objects.rbegin()->first;
    REQUIRE(std::abs(s.layout().get(upper)->pose.pos.z - middle.z - railRise) < .01);
    REQUIRE(s.store(lower));
    REQUIRE((s.layout().get(upper)->pose.pos - middle).length() < .01);

    // The vertical face below the cap blocks movement and is not a shelf.
    aim(s, middle + Vec3{-60, 0, -65});
    REQUIRE(!s.focus().shelf && s.focus().pos.y < middle.y);
    s.look(90 - s.camera().yaw, 0);
    move(s, 1., {1});
    REQUIRE(s.camera().pos.y < room.width - room.ledgeDepth);
}

double flightHeight(Room room, double x, double y) {
    // Take off from crouch, including under the low landing.
    room.spawn = {x, y, 0};
    Sandbox s(room);
    s.press("c");
    move(s, .25);
    s.press("b");
    move(s, 1., {0, 0, 1});
    return s.camera().pos.z;
}

void testCeilings(const Room& room) {
    const double x = room.closetX(), y = room.shortWall();
    // The sloped surface that the player can aim at must agree with the
    // clearance used to stop the flying camera.
    Room testRoom = room;
    testRoom.spawn = {x, room.slopeStart() - 65, 0};
    Sandbox s(testRoom);
    const Vec3 midpoint{x, (y + room.slopeStart()) * .5, (room.height + room.closetHeight) * .5};
    aim(s, midpoint);
    REQUIRE((s.focus().pos - midpoint).length() < 1.);

    const double low = flightHeight(room, x, y - 20);
    const double high = flightHeight(room, x, y - 60);
    REQUIRE(low < room.closetHeight + 20 * room.slopeTangent());
    REQUIRE(std::abs(high - low - 40 * room.slopeTangent()) < 5);
    REQUIRE(flightHeight(room, room.recessDepth + 60, y - 20) > room.height - 12);
    REQUIRE(flightHeight(room, x, room.slopeStart() - 30) > room.height - 12);

    const double landing = flightHeight(room, x, y + 35);
    REQUIRE(landing < room.closetHeight && landing > room.closetHeight - 12);
    // The stepped underside starts around the corner, never over the totes.
    const double bay = room.stairCenterX(), run = room.stairRun();
    REQUIRE(std::abs(flightHeight(room, x, y + room.closetDepth - 26) - landing) < 4);
    REQUIRE(std::abs(flightHeight(room, bay, y + 35) - landing) < 4);
    for (int i = 0; i < 2; ++i) {
        const double ceiling = flightHeight(room, bay, y - (i + .5) * run);
        REQUIRE(std::abs(landing - ceiling - (i + 1) * room.stairRise()) < 4);
    }
}

void testUnderStairs(Room room) {
    const double x = room.stairCenterX(), y = room.shortWall(), run = room.stairRun();
    room.spawn = {room.closetX(), y - 90, 0};
    room.spawnYaw = 90;
    Sandbox s(room);
    s.press("c");
    move(s, .25);
    aim(s, {room.closetX(), y, 75});
    REQUIRE(s.focus().id == -1);
    s.press("e");
    move(s, 1.7);
    // Pass between the open door and the track tote, then turn into the stair bay.
    constexpr double speed = 96, turn = 95;
    move(s, (90 + turn) / speed, {1});
    move(s, (room.closetX() - x) / speed, {0, 1});
    REQUIRE(std::abs(s.camera().pos.x - x) < 1);
    REQUIRE(std::abs(s.camera().pos.y - y - turn) < 1);

    // The expanded floor accepts a tote across the old side wall.
    aim(s, {room.stairWallX, y + room.closetDepth - 53, 0});
    REQUIRE(s.retrieve("bin.misc") && s.place());

    // Measure the actual ridge by tracing its two faces from opposite sides.
    aim(s, {x, y, 0});
    const Hit front = s.focus();
    REQUIRE(std::abs(front.top - 7.62) < .01);
    REQUIRE(std::abs(front.pos.y - y - 3.81 / 2) < .01);
    s.press("2");
    REQUIRE(!s.preview().valid && !s.place());
    aim(s, {x, y - 1.5 * run, 0});
    REQUIRE(s.preview().valid);
    for (int i = 0; i < 12; ++i) {
        s.press("pageup");
    }
    REQUIRE(!s.preview().valid); // second tread would clip a passing train
    s.press("pageup");
    s.press("pageup");
    REQUIRE(!s.preview().valid); // above the tread is the stair hall
    s.press("pagedown");
    s.press("pagedown");
    s.press("pagedown");
    REQUIRE(s.place());

    move(s, turn / speed, {1});
    move(s, .25);
    REQUIRE(std::abs(s.camera().pos.z - (94 + 7.62)) < .01);
    move(s, 2., {1});
    const double stop = s.camera().pos.y;
    REQUIRE(std::abs(stop - (y - 2 * run + 21)) < 2); // crouched head meets the third tread
    s.press("c");
    move(s, .25);
    REQUIRE(s.camera().pos.z == 94);
    aim(s, {x, y, 0});
    REQUIRE(std::abs(front.pos.y - s.focus().pos.y - 3.81) < .01);

    move(s, (y + turn - stop) / speed, {1});
    move(s, (room.closetX() - x) / speed, {0, -1});
    move(s, (turn + 90) / speed, {-1});
    REQUIRE(std::abs(s.camera().pos.y - room.spawn.y) < 1);
    s.press("c");
    move(s, .25);
    REQUIRE(s.camera().pos.z == 159);
    const auto saved = s.save();
    REQUIRE(s.load(saved) && s.save() == saved);
}

void testSlopedPlacement(Room room) {
    const double x = room.closetX(), y = room.shortWall();
    room.spawn = {x, y - 150, 0};
    Sandbox s(room);
    aim(s, {x, y - 20, 0});
    s.press("2");
    for (int i = 0; i < 16; ++i) {
        s.press("pageup");
    }
    REQUIRE(s.preview().valid && std::abs(s.preview().object.pose.pos.z - 16 * metric::rise) < .001);
    s.press("pageup"); // the next level needs more headroom
    REQUIRE(!s.preview().valid && !s.place());
    aim(s, {x, y - 60, 0});
    REQUIRE(s.place() && s.extend());
    REQUIRE(s.network().links().size() == 1);

    // A tote's far rim would penetrate the slope even with its centre clear.
    aim(s, {x - 50, y - 50, 0});
    REQUIRE(s.retrieve("bin.misc"));
    for (int i = 0; i < 14; ++i) {
        s.press("pageup");
    }
    REQUIRE(!s.preview().valid);
    aim(s, {x - 50, y - 85, 0});
    REQUIRE(s.place());
}

void testWing(Room room) {
    const double corner = room.recessDepth, y = room.shortWall();
    room.spawn = {corner + 120, y - 60, 0};
    room.spawnYaw = 90;
    Sandbox s(room);
    move(s, .86, {1});
    REQUIRE(s.camera().pos.y > y + 95);
    move(s, 1., {0, 1});
    REQUIRE(s.camera().pos.x > corner && s.camera().pos.x < corner + 25);

    // The return wall blocks even a partial overlap with the end of a track.
    aim(s, {corner + 50, y + 85, 0});
    s.press("3");
    REQUIRE(s.place() && s.extend() && s.network().links().size() == 1);
    aim(s, {corner + 15, y + 50, 0});
    s.press("2");
    REQUIRE(s.preview().valid);
    for (int i = 0; i < 20; ++i) {
        s.press("down");
    }
    REQUIRE(!s.preview().valid && !s.place());
    s.press("escape");
    s.look(90 - s.camera().yaw, 0);
    s.press("b");
    move(s, 1., {0, 1});
    REQUIRE(s.camera().pos.x > corner && s.camera().pos.x < corner + 10);
    move(s, .5, {0, -1});
    move(s, 1.5, {1});
    REQUIRE(s.camera().pos.y > room.width - 10 && s.camera().pos.y < room.width);
    move(s, .8, {-1});
    aim(s, {corner + 140, room.width - 120, 0});
    s.press("3");
    REQUIRE(s.place());

    // A diagonal can wrap around the inside corner even when its axis-aligned
    // bounds overlap the wall. Shifting the bed into the corner must fail.
    Sandbox diagonal(room);
    aim(diagonal, {corner - 8, y - 24, 0});
    diagonal.press("3");
    for (int i = 0; i < 3; ++i) {
        diagonal.press("r");
    }
    REQUIRE(diagonal.preview().valid);
    for (int i = 0; i < 14; ++i) {
        diagonal.press("right");
    }
    REQUIRE(!diagonal.preview().valid);
}
} // namespace

int main() {
    const Room room = makeRoom();
    REQUIRE(std::abs(room.slopeDegrees - 45) < .01);
    REQUIRE(std::abs(room.ledgeHeight() - 11 * railRise) < .001);
    testDoorAndTote(room);
    testDoorWhileFlying(room);
    testFurniture(room);
    testTableLamp(room);
    testLedge(room);
    testCeilings(room);
    testUnderStairs(room);
    testSlopedPlacement(room);
    testWing(room);

    RoomOptions options;
    options.recessDepth = 290;
    options.recessWidth = 270;
    options.closetWidth = 250;
    options.closetDepth = 210;
    options.closetHeight = 164;
    options.slopeDegrees = 38;
    const auto resized = makeRoom(680, 920, 280, options);
    REQUIRE(resized.shortWall() == 650 && resized.closetX() == 145);
    REQUIRE(resized.closetWidth == 250 && resized.closetDepth == 210 && resized.closetHeight == 164);
    REQUIRE(resized.slopeDegrees == 38);
    testFurniture(resized);
    testLedge(resized);
    testCeilings(resized);
    testWing(resized);
    std::cout << "Split-entry room and placement checks passed.\n";
}
