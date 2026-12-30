// Export a copy of the showcase, optionally starting specific parked engines.
//   MakeGrandTourWeb Room.sav Examples/GrandTourWeb.bin 656
//   MakeGrandTourWeb Examples/GrandTourWeb.bin     (validate only)
#include "LayoutBuilder.h"

#include <algorithm>
#include <charconv>
#include <string_view>

using namespace example;

namespace {
std::vector<uint8_t> readLayout(const char* path, bool wrapped) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const auto length = file.tellg();
    require(length >= 4 && length <= 16 * 1024 * 1024, "missing or invalid input file");
    std::vector<uint8_t> data(static_cast<size_t>(length));
    file.seekg(0);
    require(bool(file.read(reinterpret_cast<char*>(data.data()), length)), "cannot read input file");
    if (!wrapped) {
        return data;
    }

    // Playroom's USaveGame stores one TArray<uint8> with a little-endian count.
    require(std::string_view(reinterpret_cast<const char*>(data.data()), 4) == "GVAS", "expected a GVAS save");
    constexpr std::string_view magic = "PLRM";
    const auto start = std::search(data.begin(), data.end(), magic.begin(), magic.end());
    require(start != data.end() && start - data.begin() >= 8, "missing layout array");
    uint32_t count = 0;
    for (int i = 0; i < 4; ++i) {
        count |= uint32_t(start[i - 4]) << (8 * i);
    }
    require(count >= 4 && count <= data.end() - start, "invalid layout array size");
    return {start, start + count};
}

void validate(const std::vector<uint8_t>& payload) {
    Sandbox simulation;
    require(simulation.load(payload) && simulation.save() == payload, "layout failed round trip");
    std::map<Id, Id> origins;
    for (const auto& [id, object] : simulation.layout().objects) {
        if (!object.stored && object.motor() && object.running) {
            origins[id] = object.at.id;
        }
    }
    require(!origins.empty(), "showcase needs a running train");

    // Crossing conflicts in this room can take several minutes to appear.
    std::set<Id> departed, returned;
    for (int i = 0; i < 6000; ++i) {
        simulation.tick(.1);
        for (const auto& [id, start] : origins) {
            const auto& train = simulation.layout().objects.at(id);
            if (!train.running) {
                fail("train " + std::to_string(id) + " stopped near track " + std::to_string(train.at.id));
            }
            if (train.at.id != start) {
                departed.insert(id);
            } else if (departed.contains(id)) {
                returned.insert(id);
            }
        }
    }
    require(returned.size() == origins.size(), "a train did not return to its starting track");
    std::cout << simulation.layout().objects.size() << " objects, " << origins.size()
              << " trains running for 10 simulated minutes, " << payload.size() << " bytes\n";
}
} // namespace

int main(int argc, char** argv) {
    require(argc >= 2,
            "usage: MakeGrandTourWeb input.sav output.bin [motor IDs...] or MakeGrandTourWeb input.bin");
    if (argc == 2) {
        validate(readLayout(argv[1], false));
        return 0;
    }

    require(std::string_view(argv[2]).ends_with(".bin"), "choose a .bin output file");
    Sandbox source;
    require(source.load(readLayout(argv[1], true)), "cannot load this save");
    auto layout = source.layout();
    // Skip discarded construction pieces. Keep the original room furnishings
    // (including stored ones) so the library can still restore them.
    std::erase_if(layout.objects, [](const auto& pair) {
        const auto& o = pair.second;
        return o.stored && (o.rail() || o.vehicle() || o.strut());
    });
    for (int i = 3; i < argc; ++i) {
        const std::string_view arg = argv[i];
        Id id = 0;
        const auto [end, ec] = std::from_chars(arg.data(), arg.data() + arg.size(), id);
        require(ec == std::errc{} && end == arg.data() + arg.size() && layout.get(id) && layout.get(id)->motor(),
                "expected a placed motor ID");
        layout.objects.at(id).running = true;
    }

    const auto payload = encodeLayout(layout, source.network());
    validate(payload);
    std::ofstream out(argv[2], std::ios::binary);
    out.write(reinterpret_cast<const char*>(payload.data()), payload.size());
    out.close();
    require(bool(out), "cannot write output");
}
