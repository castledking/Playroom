#include "Sandbox.h"
#include <bit>
#include <set>
#include <tuple>

namespace play {
namespace {
constexpr int maxObjects = 8192;
}

Graph Layout::network(const std::set<Id>& exclude) const {
    std::vector<Piece> pieces;
    for (const auto& [id, o] : objects) {
        if (!o.stored && o.rail() && !exclude.contains(id)) {
            pieces.push_back({id, o.key, o.pose, o.branch});
        }
    }
    Graph g;
    g.build(pieces);
    return g;
}

// Called after the original graph, links and live cursors have passed validation.
// Routes 0 and 1 move to loose straights. The upper route keeps the station ID.
void Layout::splitGrandStations() {
    std::map<Id, std::array<Id, 3>> routes;
    Id freeId = 1;
    for (auto& [id, station] : objects) {
        if (!fittedStation(station.key)) {
            continue;
        }
        if (!station.stored) {
            // Keep a working bundle if there is no room for both rails. A sparse
            // layout may still have spare IDs even when the highest ID is in use.
            if (objects.size() + 2 > maxObjects) {
                continue;
            }
            const auto& def = rails().at(station.key);
            auto& tracks = routes[id];
            tracks[2] = id;
            for (int i : {0, 1}) {
                while (objects.contains(freeId)) {
                    ++freeId;
                }
                const Vec3 start = def.ports[def.paths[i].from].pos;
                const Pose pose{station.pose.world(start), station.pose.yaw};
                objects.emplace(freeId, Object{freeId, "long", pose});
                tracks[i] = freeId++;
                next = std::max(next, freeId);
            }
        }
        station.key = stationHall(station.key);
    }
    if (routes.empty()) {
        return;
    }
    for (auto& [id, car] : objects) {
        if (!car.stored && car.vehicle()) {
            if (const auto it = routes.find(car.at.id); it != routes.end()) {
                car.at.id = it->second[car.at.path];
                car.at.path = 0;
            }
        }
    }
}

std::vector<Id> Layout::adaptToRoom(const Room& room) {
    // Saves have no room identifier. The original eleven item keys and
    // tote positions distinguish the shipped rooms from arbitrary layouts.
    // A phone remains in the object table even when returned to storage.
    if (room.objects.size() < 11 ||
        std::any_of(objects.begin(), objects.end(), [](const auto& pair) { return pair.second.key == "phone"; })) {
        return {};
    }
    for (Id id = 1; id <= 11; ++id) {
        auto it = objects.find(id);
        if (it == objects.end() || it->second.key != room.objects[id - 1].key) {
            return {};
        }
    }
    auto matches = [&](Id id, Pose original) {
        const auto it = objects.find(id);
        if (it == objects.end()) {
            return false;
        }
        const auto& pose = it->second.pose;
        // The CRT or upper tote can settle when its support is removed.
        if ((id == 5 || id == 10) && pose.pos.z == 0) {
            original.pos.z = 0;
        }
        return (pose.pos - original.pos).length() < .001 && pose.yaw == original.yaw;
    };
    constexpr Vec3 rectangularTotes[] = {{314, 863, 0}, {190, 863, 0}, {252, 863, 0}, {314, 863, 34}};
    constexpr Vec3 splitTotes[] = {{174, 707, 0}, {50, 707, 0}, {112, 707, 0}, {174, 707, 34}};
    bool rectangular = false, split = false;
    for (Id id = 7; id <= 10; ++id) {
        rectangular |= matches(id, {rectangularTotes[id - 7], 0});
        split |= matches(id, {splitTotes[id - 7], 0});
    }
    // If all four totes were moved, the matching CRT and crate pair still
    // identifies the room. Stored items retain their last pose.
    if (!rectangular && !split) {
        rectangular = matches(4, {{542, 663, 0}, 32}) && matches(5, {{542, 663, 43}, 32});
        split = matches(4, {{542, 773, 0}, 32}) && matches(5, {{542, 773, 43}, 32});
    }
    if (!rectangular && !split) {
        return {};
    }

    std::vector<Id> relocate;
    auto move = [&](Id id, Pose original) {
        if (get(id) && matches(id, original)) {
            auto& item = objects.at(id);
            const auto& target = room.objects[id - 1].pose;
            item.pose = {{target.pos.x, target.pos.y, item.pose.pos.z}, target.yaw};
            relocate.push_back(id);
        }
    };
    move(1, {{294, 38, 0}, 0});
    move(3, {{549, rectangular ? 306.6 : 319.2, 0}, 0});
    move(4, {{542, rectangular ? 663. : 773., 0}, 32});
    move(5, {{542, rectangular ? 663. : 773., 43}, 32});
    if (rectangular) {
        for (Id id = 7; id <= 10; ++id) {
            move(id, {rectangularTotes[id - 7], 0});
        }
    } else {
        // Layouts imported from the original room can have rail pieces at
        // IDs 12 and 13. Only retire the exact split-entry furniture seeds.
        if (matches(12, {{278, 87, 0}, 0}) && objects.at(12).key == "chair") {
            objects.at(12).stored = true;
        }
        if (matches(13, {{557, 181.2, 0}, 0}) && objects.at(13).key == "floorlamp") {
            objects.at(13).stored = true;
        }
    }
    const auto phone = std::find_if(room.objects.begin(), room.objects.end(),
                                    [](const Seed& seed) { return seed.key == "phone"; });
    if (phone != room.objects.end() && next <= maxObjects) {
        objects.emplace(next, Object{next, phone->key, phone->pose});
        ++next;
    }
    return relocate;
}

namespace {
// Stable little-endian payload for both USaveGame and portable integration tests.
constexpr uint32_t magic = 0x4d524c50; // PLRM
constexpr uint32_t version = 3;
struct Writer {
    std::vector<uint8_t> data;
    void u32(uint32_t n) {
        for (int i = 0; i < 4; ++i) {
            data.push_back(uint8_t(n >> (8 * i)));
        }
    }
    void number(double x) {
        const auto bits = std::bit_cast<uint64_t>(x);
        u32(uint32_t(bits));
        u32(uint32_t(bits >> 32));
    }
    void key(const std::string& s) {
        u32(uint32_t(s.size()));
        data.insert(data.end(), s.begin(), s.end());
    }
};

struct Reader {
    const std::vector<uint8_t>& data;
    size_t offset = 0;
    bool good = true;
    uint32_t u32() {
        if (offset + 4 > data.size()) {
            good = false;
            return 0;
        }
        uint32_t n = 0;
        for (int i = 0; i < 4; ++i) {
            n |= uint32_t(data[offset++]) << (8 * i);
        }
        return n;
    }
    int integer(int limit) {
        const auto n = u32();
        if (n > uint32_t(limit)) {
            good = false;
            return 0;
        }
        return int(n);
    }
    double number() {
        uint64_t bits = u32();
        bits |= uint64_t(u32()) << 32;
        const double x = std::bit_cast<double>(bits);
        if (!std::isfinite(x) || std::abs(x) > 1e6) {
            good = false;
        }
        return x;
    }
    std::string key() {
        const size_t count = integer(128);
        if (offset + count > data.size()) {
            good = false;
            return {};
        }
        std::string s(data.begin() + offset, data.begin() + offset + count);
        offset += count;
        return s;
    }
};
using Edge = std::tuple<int, int, int, int>;
Edge edge(Link l) {
    if (l.a > l.b) {
        return {l.b, l.portB, l.a, l.portA};
    }
    return {l.a, l.portA, l.b, l.portB};
}

// A v1 tower owned the lower straight (path 0, ports 0 and 1). Keep the
// tower ID on the upper crossing and move the old floor line to its own ID.
struct TowerMigration {
    std::map<Id, Id> lowerTracks;
    std::set<Id> newIds;

    bool translate(Id& id, int& index, int lowerCount) const {
        // A stale reference must not become valid because we allocated its ID.
        if (newIds.count(id)) {
            return false;
        }
        if (const auto it = lowerTracks.find(id); it != lowerTracks.end()) {
            if (index < lowerCount) {
                id = it->second;
            } else {
                index -= lowerCount;
            }
        }
        return true;
    }

    bool split(Layout& layout) {
        Id freeId = 1;
        for (auto& [id, item] : layout.objects) {
            if (item.stored || item.key != "tower") {
                continue;
            }
            while (layout.objects.count(freeId)) {
                ++freeId;
            }
            if (freeId > maxObjects) {
                return false;
            }
            layout.objects.emplace(freeId, Object{freeId, "short", item.pose});
            layout.next = std::max(layout.next, freeId + 1);
            lowerTracks.emplace(id, freeId);
            newIds.insert(freeId);
            if (item.pose.pos.z > 0) {
                // A suspended v1 tower can't be grounded without breaking its
                // routes. Use the matching crossing at the original deck height.
                item.key = "crossing.compact";
                item.pose.pos.z += railRise;
            }
        }
        for (auto& [id, item] : layout.objects) {
            if (item.vehicle() && !item.stored && !translate(item.at.id, item.at.path, 1)) {
                return false;
            }
        }
        return true;
    }
};
} // namespace

std::vector<uint8_t> encodeLayout(const Layout& state, const Graph& graph) {
    Writer w;
    w.u32(magic);
    w.u32(version);
    w.u32(state.open);
    w.u32(uint32_t(state.objects.size()));
    for (const auto& [id, o] : state.objects) {
        w.u32(id);
        w.key(o.key);
        w.u32(o.stored);
        w.number(o.pose.pos.x);
        w.number(o.pose.pos.y);
        w.number(o.pose.pos.z);
        w.number(o.pose.yaw);
        w.u32(o.branch);
        w.u32(o.at.id);
        w.u32(o.at.path);
        w.number(o.at.distance);
        w.u32(o.at.facing < 0);
        w.u32(o.parent);
        w.number(o.speed);
        w.u32(o.running);
    }
    w.u32(uint32_t(graph.links().size()));
    for (auto l : graph.links()) {
        w.u32(l.a);
        w.u32(l.portA);
        w.u32(l.b);
        w.u32(l.portB);
    }
    return std::move(w.data);
}

std::optional<Layout> decodeLayout(const std::vector<uint8_t>& bytes,
                                   const std::map<std::string, Item>& catalogue) {
    Reader r{bytes};
    if (r.u32() != magic) {
        return {};
    }
    const uint32_t format = r.u32();
    if (format < 1 || format > version) {
        return {};
    }
    Layout result;
    result.open = r.integer(1) != 0;
    const int count = r.integer(maxObjects);
    for (int i = 0; i < count && r.good; ++i) {
        Object o;
        o.id = r.integer(maxObjects);
        o.key = r.key();
        // v1/v2 bends used 38 cm cubic paths. Resolve their original geometry
        // before rebuilding links or interpreting a train's distance along a path.
        // v3 saves keep the distinct keys so old and new radii can coexist.
        if (format < 3) {
            o.key = legacyKey(o.key);
        }
        o.stored = r.integer(1) != 0;
        o.pose = {{r.number(), r.number(), r.number()}, r.number()};
        o.branch = r.integer(switchSettings(o.key) - 1);
        o.at.id = r.integer(maxObjects);
        o.at.path = r.integer(255);
        o.at.distance = r.number();
        o.at.facing = r.integer(1) ? -1 : 1;
        o.parent = r.integer(maxObjects);
        o.speed = r.number();
        o.running = r.integer(1) != 0;
        const auto item = catalogue.find(o.key);
        if (!r.good || !o.id || item == catalogue.end()) {
            return {};
        }
        o.role = item->second.role;
        if (groundOnly(o.key) && !o.stored) {
            if (o.pose.pos.z < -.001 || (format != 1 && o.pose.pos.z > .001)) {
                return {};
            }
            if (o.pose.pos.z <= .001) {
                o.pose.pos.z = 0;
            }
        }
        if ((o.branch && (!o.rail() || rails().at(o.key).switchPort < 0)) || std::abs(o.speed) > 90 ||
            (o.running && (!o.motor() || o.stored)) || !result.objects.emplace(o.id, o).second) {
            return {};
        }
        result.next = std::max(result.next, o.id + 1);
    }
    TowerMigration migration;
    if (!r.good || (format == 1 && !migration.split(result))) {
        return {};
    }
    const auto graph = result.network();
    std::set<Edge> edges;
    for (auto l : graph.links()) {
        edges.insert(edge(l));
    }
    if (size_t(r.integer(maxObjects * 4)) != edges.size()) {
        return {};
    }
    while (!edges.empty()) {
        Link l{r.integer(maxObjects), r.integer(255), r.integer(maxObjects), r.integer(255)};
        if (!r.good || !migration.translate(l.a, l.portA, 2) || !migration.translate(l.b, l.portB, 2) ||
            !edges.erase(edge(l))) {
            return {};
        }
    }
    if (!r.good || r.offset != bytes.size()) {
        return {};
    }
    std::set<Id> coupled;
    for (const auto& [id, o] : result.objects) {
        if (o.onFloor() && !o.stored) {
            if (o.pose.pos.z != 0 || o.running || o.parent || o.at.path || o.at.distance != 0) {
                return {};
            }
        } else if (o.vehicle() && !o.stored && !graph.valid(o.at)) {
            return {};
        }
        if (!o.parent) {
            continue;
        }
        if (o.stored || !o.carriage() || !coupled.insert(o.parent).second) {
            return {};
        }
        const Object* p = &o;
        for (int depth = 0; p->parent; ++depth) {
            p = result.get(p->parent);
            if (!p || !p->vehicle() || depth >= count) {
                return {};
            }
        }
        if (!p->motor() || p->onFloor()) {
            return {};
        }
    }
    return result;
}
} // namespace play
