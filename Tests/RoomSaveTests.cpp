#include "Sandbox.h"
#include <cstdlib>
#include <iostream>

namespace {
using namespace play;

void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "RoomSaveTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define EXPECT(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)

std::vector<uint8_t> save(const Layout& layout) {
    return encodeLayout(layout, layout.network());
}

// Reproduce the shipped rectangular room independently of the migration.
Layout rectangular() {
    Layout layout = Sandbox().layout();
    // The original room had eleven defaults, before the chair and floor lamp.
    layout.objects.erase(layout.objects.upper_bound(11), layout.objects.end());
    const double depth = 600, width = 730;
    layout.objects.at(1).pose = {{294, 38, 0}, 0};
    layout.objects.at(3).pose = {{depth - 51, .42 * width, 0}, 0};
    layout.objects.at(4).pose = {{depth - 58, width - 67, 0}, 32};
    layout.objects.at(5).pose = {{depth - 58, width - 67, 43}, 32};
    for (auto [id, shift] : {std::pair{7, 62}, {8, -62}, {9, 0}, {10, 62}}) {
        layout.objects.at(id).pose = {{.42 * depth + shift, width + 133, id == 10 ? 34. : 0.}, 0};
    }
    return layout;
}

Layout splitEntry() {
    Layout layout = Sandbox().layout();
    layout.objects.erase(layout.objects.upper_bound(11), layout.objects.end());
    layout.objects.at(1).pose = {{294, 38, 0}, 0};
    layout.objects.at(3).pose = {{549, .38 * 840, 0}, 0};
    layout.objects.at(4).pose = {{542, 773, 0}, 32};
    layout.objects.at(5).pose = {{542, 773, 43}, 32};
    layout.objects.emplace(12, Object{12, "chair", {{278, 87, 0}, 0}});
    layout.objects.emplace(13, Object{13, "floorlamp", {{557, .38 * 840 - 138, 0}, 0}});
    return layout;
}

void migrateDefaults() {
    for (uint8_t version : {1, 2}) {
        auto layout = rectangular();
        layout.open = true;
        layout.objects.emplace(12, Object{12, "long", {{200, 260, 0}, 0}});
        layout.objects.emplace(13, Object{13, "long", {{240, 260, 0}, 0}});
        Object engine{14, "engine"};
        engine.at = {12, 0, 20, 1};
        engine.running = true;
        layout.objects.emplace(14, engine);
        auto bytes = save(layout);
        bytes[4] = version;
        Sandbox game;
        const auto furniture = game.layout();
        EXPECT(game.load(bytes));
        for (const auto& [id, item] : furniture.objects) {
            if (id <= 11) {
                layout.objects.at(id) = item;
            }
        }
        auto phone = furniture.objects.at(12);
        EXPECT(phone.key == "phone");
        phone.id = 15;
        layout.objects.emplace(phone.id, phone);
        EXPECT(game.save() == save(layout));
        EXPECT(game.network().links().size() == 1);
        const auto migrated = game.save();
        EXPECT(game.load(migrated) && game.save() == migrated);
        game.tick(.2);
        EXPECT(game.layout().get(14)->at.distance > engine.at.distance);
    }
}

void migrateSplitEntry() {
    Sandbox game;
    const auto fresh = game.layout();
    auto before = splitEntry();
    before.open = true;
    before.objects.emplace(14, Object{14, "short", {{200, 140, 0}, 0}});
    EXPECT(game.load(save(before)));
    const auto& after = game.layout();
    for (Id id : {1, 3, 4, 5}) {
        const auto& original = fresh.get(id)->pose;
        const auto& restored = after.get(id)->pose;
        EXPECT((original.pos - restored.pos).length() < .001 && original.yaw == restored.yaw);
    }
    EXPECT(after.open && after.objects.at(12).stored && after.objects.at(13).stored);
    EXPECT(after.get(14) && after.get(14)->key == "short");
    EXPECT(after.get(15) && after.get(15)->key == "phone" && after.next == 16);
    EXPECT((after.get(15)->pose.pos - fresh.get(12)->pose.pos).length() < .001);
    const auto converted = game.save();
    EXPECT(game.load(converted) && game.save() == converted);

    // A player can pull the retired chair back out and return the phone to
    // storage. Reopening a new save must keep those choices.
    auto edited = game.layout();
    edited.objects.at(12).stored = false;
    edited.objects.at(15).stored = true;
    edited.objects.at(1).pose = before.objects.at(1).pose;
    const auto bytes = save(edited);
    EXPECT(game.load(bytes) && game.save() == bytes);
}

void preserveSplitEdits() {
    Sandbox game;
    auto before = splitEntry();
    before.objects.at(1).pose = {{310, 155, 0}, 22};
    before.objects.at(3).stored = true;
    before.objects.at(12).pose = {{160, 195, 0}, 25};
    before.objects.at(13).pose = {{145, 315, 0}, 90};
    const auto ledge = game.layout().get(12)->pose;
    before.objects.emplace(30, Object{30, "bear", ledge});
    EXPECT(game.load(save(before)));
    for (Id id : {1, 12, 13, 30}) {
        const auto* item = game.layout().get(id);
        EXPECT(item && (item->pose.pos - before.get(id)->pose.pos).length() < .001 &&
               item->pose.yaw == before.get(id)->pose.yaw);
    }
    EXPECT(game.layout().objects.at(3).stored);
    EXPECT(game.layout().objects.at(31).key == "phone" && game.layout().objects.at(31).stored);
    const auto bytes = game.save();
    EXPECT(game.load(bytes) && game.save() == bytes);

    // Converted examples carry tracks at the IDs used by the retired props.
    before = splitEntry();
    before.objects.at(12).key = "short";
    before.objects.at(13).key = "short";
    for (Id id = 7; id <= 10; ++id) {
        before.objects.at(id).pose.pos = {200. + (id - 7) * 70, 210, 0};
    }
    EXPECT(game.load(save(before)));
    EXPECT(game.layout().get(12) && game.layout().get(13));
    EXPECT(game.layout().get(14) && game.layout().get(14)->key == "phone");
    for (Id id = 7; id <= 10; ++id) {
        EXPECT((game.layout().get(id)->pose.pos - before.get(id)->pose.pos).length() < .001);
    }
}

void preserveEdits() {
    auto layout = rectangular();
    layout.objects.at(3).pose = {{345, 350, 0}, 84};
    layout.objects.at(7).stored = true;
    layout.objects.at(10).pose.pos.z = 0; // The top tote settled when its base was removed.
    layout.objects.at(8).pose = {{220, 120, 0}, 45};
    Sandbox game;
    const Pose shelf = game.layout().get(10)->pose;
    EXPECT(game.load(save(layout)));
    EXPECT(!game.layout().get(7) && game.layout().objects.at(7).stored);
    EXPECT(game.layout().get(10)->pose.pos.z == 0);
    EXPECT(game.layout().get(10)->pose.pos.y == shelf.pos.y);
    for (Id id : {3, 8}) {
        const Pose pose = game.layout().get(id)->pose;
        EXPECT((pose.pos - layout.get(id)->pose.pos).length() == 0 && pose.yaw == layout.get(id)->pose.yaw);
    }
    // A user can still deliberately return a piece to its old position.
    auto current = game.layout();
    current.objects.at(3).pose = rectangular().objects.at(3).pose;
    const auto bytes = save(current);
    EXPECT(game.load(bytes) && game.save() == bytes);
}

void preserveDoorClearance() {
    auto room = makeRoom();
    Sandbox game(room);
    auto before = game.layout();
    before.open = true;
    // A short rail alongside the former side wall cleared the old door.
    before.objects.emplace(14, Object{14, "short", {room.hinge + Vec3{-50, 12, 0}, 0}});
    const auto bytes = save(before);
    EXPECT(game.load(bytes) && game.save() == bytes);
    EXPECT(game.frame(1).parts[1].pose.yaw == 114);
    EXPECT(game.store(14));
    for (int i = 0; i < 10; ++i) {
        game.tick(.1);
    }
    EXPECT(game.frame(1).parts[1].pose.yaw == room.openYaw);
}

void rejectConflict() {
    const auto room = makeRoom();
    Sandbox game(room);
    const auto initial = game.save();
    EXPECT(game.store(1));
    const auto edited = game.save();
    EXPECT(game.retrieve("short"));
    const Vec3 bin = game.layout().get(9)->pose.pos;
    for (Vec3 start : {Vec3{room.recessDepth - 18, room.shortWall() + 30, 0},
                       Vec3{60, room.shortWall() - 8, room.closetHeight + 18},
                       Vec3{room.closetX() - 20, room.hinge.y, 0}, bin}) {
        auto layout = rectangular();
        layout.objects.emplace(12, Object{12, "long", {start, 0}});
        EXPECT(!game.load(save(layout)));
        EXPECT(game.save() == edited && game.preview().object.key == "short");
    }
    game.undo();
    EXPECT(game.save() == initial);
}
} // namespace

int main() {
    migrateDefaults();
    migrateSplitEntry();
    preserveSplitEdits();
    preserveEdits();
    preserveDoorClearance();
    rejectConflict();
    std::cout << "Room save tests passed\n";
}
