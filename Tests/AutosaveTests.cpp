#include "Autosave.h"
#include "Sandbox.h"

#include <cstdlib>
#include <iostream>

namespace {
using namespace play;

void check(bool ok, const char* expression, int line) {
    if (!ok) {
        std::cerr << "AutosaveTests.cpp:" << line << ": " << expression << " failed\n";
        std::exit(1);
    }
}
#define CHECK(...) check((__VA_ARGS__), #__VA_ARGS__, __LINE__)

void captureEdits() {
    Sandbox room;
    Autosave autosave;
    int attempts = 0;
    bool writable = true;
    std::vector<uint8_t> last;
    auto write = [&](int slot, const std::vector<uint8_t>& bytes) {
        CHECK(slot == 3);
        ++attempts;
        if (writable) {
            last = bytes;
        }
        return writable;
    };
    room.setSlot(3);
    CHECK(!autosave.due(room, 1000));
    CHECK(autosave.capture(room, write));
    CHECK(attempts == 0);

    autosave.start(room);
    const auto original = room.save();
    room.setSlot(4); // Choosing a quick-save target does not reassign autosaves.
    CHECK(room.retrieve("short"));
    CHECK(!autosave.due(room, 5));
    CHECK(autosave.due(room, 55));
    CHECK(autosave.capture(room, write));
    CHECK(attempts == 0);
    room.press("escape");
    CHECK(room.operate(-1));
    CHECK(!autosave.due(room, 4));
    room.undo();
    CHECK(!autosave.due(room, 4));
    CHECK(autosave.due(room, 1));
    CHECK(autosave.capture(room, write));
    CHECK(attempts == 0); // Undo restored exactly the baseline.
    room.undo(true);
    CHECK(autosave.due(room, 5));
    CHECK(autosave.capture(room, write));
    CHECK(attempts == 1 && last == room.save() && last != original);
    CHECK(autosave.capture(room, write));
    CHECK(attempts == 1); // Pausing immediately after a save does not rotate history.

    for (int i = 1; i <= 15; ++i) {
        CHECK(room.operate(-1));
        CHECK(autosave.due(room, 2) == (i == 15));
    }
    writable = false;
    CHECK(!autosave.capture(room, write));
    CHECK(attempts == 2 && last != room.save());
    CHECK(!autosave.due(room, .5));
    writable = true;
    CHECK(autosave.due(room, 4.5));
    CHECK(autosave.capture(room, write));
    CHECK(attempts == 3 && last == original);

    // A held object is a preview. Recovery must retain its last committed placement.
    const auto& item = room.layout().objects.begin()->second;
    CHECK(room.retrieve(item.key, item.id));
    CHECK(room.operate(-1));
    CHECK(autosave.capture(room, write));
    Sandbox restored;
    CHECK(restored.load(last));
    CHECK(restored.layout().open && restored.layout().get(item.id));
    CHECK(restored.preview().object.key.empty() && restored.save() == last);
    autosave.stop();
    CHECK(room.operate(-1));
    CHECK(autosave.capture(room, write));
    CHECK(!autosave.due(room, 90) && attempts == 4);
    autosave.start(room);
    CHECK(autosave.slot() == 4);
    CHECK(autosave.capture(room, write));
    CHECK(attempts == 4);
}

void rotation() {
    // Simulate a profile with an older per-slot history and a negative file clock.
    std::map<std::pair<int, int>, SlotInfo> files;
    files[{3, 2}] = {true, "", -10};
    files[{4, 0}] = {true, "", -11};
    files[{3, 1}] = {true, "", -30};
    files[{1, 0}] = {true, "", -40};
    auto read = [&](int slot, int index) {
        auto it = files.find({slot, index});
        return it == files.end() ? SlotInfo{} : it->second;
    };
    auto recent = recentAutosaves(read);
    CHECK(recent.size() == 3 && recent[0].slot == 3 && recent[0].index == 2);
    CHECK(recent[1].slot == 4 && recent[2].slot == 3 && recent[2].index == 1);
    auto remove = [&](int slot, int index) { CHECK(files.erase({slot, index}) == 1); };
    CHECK(!rotateAutosaves(7, read, [](int, const SlotInfo&) { return false; }, remove));
    CHECK(files.size() == 4); // A failed write cannot expire a single copy.
    int64_t time = -10;
    for (int slot : {4, 4, 4, 4, 9, 2, 1}) {
        auto write = [&](int index, const SlotInfo& latest) {
            CHECK(index >= 0 && index < autosaveCount && latest.ticks == time);
            files[{slot, index}] = {true, "", ++time};
            return true;
        };
        CHECK(rotateAutosaves(slot, read, write, remove));
        recent = recentAutosaves(read);
        CHECK(files.size() == 3 && recent.size() == 3);
        CHECK(recent[0].slot == slot && recent[0].file.ticks == time);
        CHECK(recent[1].file.ticks == time - 1 && recent[2].file.ticks == time - 2);
    }
    CHECK(recent[1].slot == 2 && recent[2].slot == 9);
}

void motion() {
    Sandbox room;
    for (int i = 0; i < 84; ++i) {
        room.tick(1. / 60., {1, 0, 0});
    }
    room.look(0, -55);
    room.press("1");
    CHECK(room.place());
    for (int i = 0; i < 7; ++i) {
        CHECK(room.extend());
    }
    room.press("4");
    CHECK(room.place());
    room.press("t");
    Autosave autosave;
    autosave.start(room);
    room.tick(.1);
    CHECK(!autosave.due(room, 59));
    CHECK(autosave.due(room, 1));
    int copies = 0;
    CHECK(autosave.capture(room, [&](int, const std::vector<uint8_t>& bytes) {
        ++copies;
        Sandbox replay;
        return replay.load(bytes) && replay.save() == bytes && replay.network().links().size() == 8;
    }));
    CHECK(copies == 1);
    room.press("x");
    CHECK(autosave.due(room, 5));
}
} // namespace

int main() {
    rotation();
    captureEdits();
    motion();
}
