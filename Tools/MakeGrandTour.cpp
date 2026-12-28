// Builds the "Grand Tour" example layout with the portable sandbox core and
// writes the raw PLRM payload. Wrap it into a USaveGame file afterwards:
//   python3 Scripts/splice_save.py Examples/GrandTour.sav build/GrandTour.bin Examples/GrandTourR40.sav
// The layout is validated here (snap, closure, links, 240 s of traffic)
// before anything is written, so a broken design cannot ship silently.
#include "Sandbox.h"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>

using namespace play;

namespace {
[[noreturn]] void fail(const std::string& what) {
    std::cerr << "MakeGrandTour: " << what << "\n";
    std::exit(1);
}
void require(bool ok, const std::string& what) {
    if (!ok) {
        fail(what);
    }
}
bool near(Vec3 a, Vec3 b, double tol = 1e-6) {
    return (a - b).length() < tol;
}

// A free socket in the world: where the next piece must mate, and which way
// that socket faces out of the already-placed piece.
struct Socket {
    Vec3 pos;
    double outwardYaw = 0;
};
Socket socketOf(const Piece& piece, int port) {
    const Port& p = rails().at(piece.key).ports.at(port);
    return {piece.pose.world(p.pos), piece.pose.yaw + p.yaw};
}
// Pose that mates this piece's local port onto the free socket.
Pose attach(const std::string& key, int port, Socket socket) {
    const Port& p = rails().at(key).ports.at(port);
    const double yaw = std::remainder(socket.outwardYaw + 180. - p.yaw, 360.);
    return {socket.pos - p.pos.rotated(yaw), yaw};
}

struct Builder {
    Layout layout;
    std::vector<Piece> placed; // rail pieces, in build order
    std::map<std::string, Id> named;

    Id addObject(const std::string& key, Pose pose, int branch = 0) {
        Object o;
        o.id = layout.next++;
        o.key = key;
        o.pose = pose;
        o.branch = branch;
        layout.objects.emplace(o.id, o);
        return o.id;
    }
    // Validate against everything placed so far, then commit a rail piece.
    Id addRail(const std::string& key, Pose pose, int branch = 0, const std::string& name = "") {
        Piece candidate{layout.next, key, pose, branch};
        Graph graph;
        graph.build(placed);
        const Snap snap = graph.snap(candidate, 0);
        require(snap.valid, "invalid placement for " + key + " at (" + std::to_string(pose.pos.x) + "," +
                                std::to_string(pose.pos.y) + "," + std::to_string(pose.pos.z) +
                                ") yaw " + std::to_string(pose.yaw));
        placed.push_back(candidate);
        if (!name.empty()) {
            named[name] = candidate.id;
        }
        return addObject(key, pose, branch);
    }
    const Piece& piece(Id id) const {
        for (const Piece& p : placed) {
            if (p.id == id) {
                return p;
            }
        }
        fail("unknown piece id");
    }
    // Chain a standard piece onto the free socket; returns the new free socket
    // at the chosen exit port.
    Socket chain(Socket from, const std::string& key, int exitPort = 1, int branch = 0,
                 const std::string& name = "") {
        const Id id = addRail(key, attach(key, 0, from), branch, name);
        return socketOf(piece(id), exitPort);
    }
    // Chain by mating a non-zero port (e.g. the high end of a descending incline).
    Socket chainVia(Socket from, const std::string& key, int attachPort, int exitPort = 0,
                    const std::string& name = "") {
        const Id id = addRail(key, attach(key, attachPort, from), 0, name);
        return socketOf(piece(id), exitPort);
    }
    Graph graph() const {
        Graph g;
        g.build(placed);
        return g;
    }
};

Cursor behind(const Graph& graph, Cursor at, double distance) {
    require(graph.advance(at, -distance), "could not step back for a carriage");
    return at;
}
} // namespace

int main(int argc, char** argv) {
    Sandbox base;
    Builder b;
    b.layout = base.layout(); // seeded furniture, bins and bear keep their IDs
    b.layout.open = true;      // cupboard open, like the shipped examples

    // ---- Ground main line: rounded rectangle, counter-clockwise ----------
    // South side runs +X at y=220 from x=150. Straights: S160 E80 N160 W80.
    const Id first = b.addRail("station", {{150, 220, 0}, 0}, 0, "station");
    Socket c = socketOf(b.piece(first), 1);
    c = b.chain(c, "long");
    c = b.chain(c, "long", 1, 0, "southMid"); // the tower arch sits over this one
    c = b.chain(c, "long");
    c = b.chain(c, "curve");
    c = b.chain(c, "curve"); // SE corner, now heading +Y
    c = b.chain(c, "long");
    const Socket eastEnd = c;
    // Left switch on the east side: straight route continues the loop, the
    // branch (port 2) diverges north-east towards the mountain spur.
    const Id switchId = b.addRail("left", attach("left", 0, eastEnd), 0, "switch");
    const Socket branch = socketOf(b.piece(switchId), 2);
    c = socketOf(b.piece(switchId), 1);
    c = b.chain(c, "curve");
    c = b.chain(c, "curve"); // NE corner, heading -X
    c = b.chain(c, "long");
    c = b.chain(c, "long");
    // Tunnel hill on the north side: lower track is part of the loop (chain
    // uses port 0 -> port 1), upper track gets stub branches later.
    c = b.chain(c, "hill.straight", 1, 0, "hill");
    const Id hillId = b.named.at("hill");
    c = b.chain(c, "short");
    c = b.chain(c, "long");
    c = b.chain(c, "curve");
    c = b.chain(c, "curve"); // NW corner, heading -Y
    c = b.chain(c, "long");
    c = b.chain(c, "long");
    c = b.chain(c, "curve");
    c = b.chain(c, "curve"); // SW corner, should land back on the station
    require(near(c.pos, Vec3{150, 220, 0}, 1e-6), "ground loop does not close");
    require(b.graph().links().size() == 21, "ground loop should have 21 links");

    // ---- Double tower over the south straight ------------------------------
    const Id towerId = b.addRail("tower", {{240, 220, 0}, 0}, 0, "tower");
    const Piece tower = b.piece(towerId); // Later insertions can reallocate the piece vector.

    // ---- Elevated loop at z=12 through the tower's across-arch track -------
    // Counter-clockwise: southbound through the tower, then east, north, west.
    Socket e = socketOf(tower, 0); // south face of the upper crossing
    e = b.chain(e, "long");
    e = b.chain(e, "curve");
    e = b.chain(e, "curve"); // SW corner, heading +X
    e = b.chain(e, "bridge.red", 1, 0, "redBridge");
    e = b.chain(e, "long");
    e = b.chain(e, "short");
    e = b.chain(e, "curve");
    e = b.chain(e, "curve"); // SE corner, heading +Y
    e = b.chain(e, "bridge");
    e = b.chain(e, "long");
    e = b.chain(e, "long");
    e = b.chain(e, "curve");
    e = b.chain(e, "curve"); // NE corner, heading -X
    // Leave the fork below clear of both pairs of bridge feet.
    e = b.chain(e, "long");
    e = b.chain(e, "short");
    e = b.chain(e, "bridge.blue");
    e = b.chain(e, "curve");
    e = b.chain(e, "curve"); // NW corner, heading -Y back to the tower
    e = b.chain(e, "long");
    e = b.chain(e, "short");
    const Socket towerNorth = socketOf(tower, 1);
    require(near(e.pos, towerNorth.pos, 1e-6), "elevated loop does not close on the tower");

    // ---- Tower along-arch track: two descending sidings --------------------
    Socket s = b.chain(socketOf(tower, 3), "curve");       // east face, bends NE
    s = b.chainVia(s, "incline", 1);                       // descend to the floor
    b.chain(s, "stop", 0, 0, "eastStop");                  // terminus inside the loop
    Socket w = b.chain(socketOf(tower, 2), "curve");       // west face, bends SW
    w = b.chainVia(w, "incline", 1);
    b.chain(w, "stop", 0, 0, "westStop");                  // terminus outside, SW

    // ---- Hill upper track: descending branch north, lookout stub south -----
    Socket h = b.chainVia(socketOf(b.piece(hillId), 2), "incline", 1);
    b.chain(h, "stop", 0, 0, "hillNorthStop");
    Socket hs = b.chain(socketOf(b.piece(hillId), 3), "short");
    b.chain(hs, "stop", 0, 0, "hillSouthStop");

    // ---- Mountain spur from the east switch --------------------------------
    Socket m = b.chain(branch, "curve"); // straighten to heading +Y
    m = b.chain(m, "long", 1, 0, "spurLong1");
    m = b.chain(m, "long", 1, 0, "spurLong2");
    m = b.chain(m, "incline.mountain");
    b.chain(m, "mountain", 0, 0, "mountain");

    Graph finalGraph = b.graph();
    require(finalGraph.links().size() == 57,
            "expected 57 links, got " + std::to_string(finalGraph.links().size()));
    int towerLinks = 0;
    for (const Link& l : finalGraph.links()) {
        towerLinks += (l.a == towerId || l.b == towerId);
    }
    require(towerLinks == 4, "all four tower sockets must be connected");
    // Every piece must still validate exactly in the finished network.
    for (const Piece& p : b.placed) {
        require(finalGraph.snap(p, 0).valid, "final overlap check failed for " + p.key);
    }

    // ---- Furniture clearance for low track ---------------------------------
    const auto roomFrame = base.frame(16. / 9);
    const Shapes footprint{{{0, 0, trainClearance / 2}, {railWidth, railWidth, trainClearance}, 0}};
    auto insideFurniture = [&](Vec3 p) {
        for (const auto& part : roomFrame.parts) {
            if (part.id > 0 && overlapsSolid({p, 0}, footprint, part.pose, *part.shapes)) {
                return true;
            }
        }
        return false;
    };
    std::vector<Vec3> groundSamples;
    for (const Piece& p : b.placed) {
        for (const Path& path : rails().at(p.key).paths) {
            for (double d = 0; d <= path.length; d += 4) {
                const Vec3 world = p.pose.world(path.sample(d).pos);
                if (world.z < 6) {
                    require(!insideFurniture(world), "ground track runs through furniture");
                    groundSamples.push_back(world);
                }
            }
        }
    }

    // ---- Struts under raised joints (never through a ground track) ---------
    int struts = 0;
    auto addStrut = [&](Vec3 joint, double yaw) {
        for (const Vec3& g : groundSamples) {
            if (std::hypot(g.x - joint.x, g.y - joint.y) < 9) {
                return; // a ground line passes here; the structure carries itself
            }
        }
        if (insideFurniture(joint)) {
            return;
        }
        b.addObject("strut", {{joint.x, joint.y, 0}, yaw});
        ++struts;
    };
    for (const Link& l : finalGraph.links()) {
        const auto selfSupporting = [](const Piece& piece) {
            return isBridge(piece.key) || piece.key == "tower" || tunnelHill(piece.key);
        };
        if (selfSupporting(b.piece(l.a)) || selfSupporting(b.piece(l.b))) {
            continue;
        }
        const Socket a = socketOf(b.piece(l.a), l.portA);
        if (std::abs(a.pos.z - railRise) < 1e-6) {
            addStrut(a.pos, a.outwardYaw);
        }
    }
    require(struts == 15, "expected one loose strut at each of 15 clear joints");

    // ---- Trains --------------------------------------------------------------
    auto addVehicle = [&](const std::string& key, Cursor at, Id parent, double speed, bool running) {
        Object o;
        o.id = b.layout.next++;
        o.key = key;
        o.at = at;
        o.parent = parent;
        o.speed = speed;
        o.running = running;
        o.role = key == "engine" ? VehicleRole::Engine : VehicleRole::Carriage;
        b.layout.objects.emplace(o.id, o);
        return o.id;
    };
    // Ground: engine + two carriages, running.
    const Cursor groundEngine{b.named.at("station"), 0, 20, 1};
    const Id gEngine = addVehicle("engine", groundEngine, 0, 27, true);
    const Id gCar1 = addVehicle("car", behind(finalGraph, groundEngine, 16), gEngine, 27, false);
    addVehicle("car", behind(finalGraph, groundEngine, 32), gCar1, 27, false);
    // Elevated: engine + one carriage running the other way (facing -1).
    const Cursor skyEngine{b.named.at("redBridge"), 0, 20, -1};
    const Id sEngine = addVehicle("engine", skyEngine, 0, 22, true);
    Cursor skyCar = skyEngine;
    require(finalGraph.advance(skyCar, 16), "could not step ahead for the elevated carriage");
    addVehicle("car", skyCar, sEngine, 22, false);
    // Parked: mountain engine and tower-siding engine, ready for T.
    addVehicle("engine", Cursor{b.named.at("spurLong2"), 0, 30, 1}, 0, 18, false);
    addVehicle("engine", Cursor{b.named.at("westStop"), 0, 6, 1}, 0, 18, false);

    // ---- Encode, round-trip and traffic-test --------------------------------
    const std::vector<uint8_t> payload = encodeLayout(b.layout, b.layout.network());
    Sandbox check;
    require(check.load(payload), "layout does not decode");
    require(check.save() == payload, "layout does not round-trip exactly");
    require(check.network().links().size() == 57, "link count changed after load");

    std::map<Id, Vec3> startPos;
    for (const auto& [id, o] : check.layout().objects) {
        if (o.vehicle() && !o.stored) {
            startPos[id] = check.network().sample(o.at).pos;
        }
    }
    bool underTower = false, overTower = false, throughTunnel = false, overHill = false;
    for (int step = 0; step < 960; ++step) { // 240 simulated seconds
        check.tick(.25);
        for (const auto& [id, o] : check.layout().objects) {
            if (!o.motor() || o.stored) {
                continue;
            }
            if (id == gEngine || id == sEngine) {
                require(o.running, "a running engine stopped unexpectedly");
            }
            const Vec3 pos = check.network().sample(o.at).pos;
            const Vec3 inTower = tower.pose.local(pos);
            underTower |= o.at.id != towerId && std::abs(inTower.z) < .001 &&
                          std::abs(inTower.x - towerHalfSpan) < 4 && std::abs(inTower.y) < 1;
            overTower |= o.at.id == towerId;
            throughTunnel |= o.at.id == hillId && o.at.path == 0;
            overHill |= o.at.id == hillId && o.at.path == 1;
        }
    }
    for (Id id : {gEngine, sEngine}) {
        const Object* engine = check.layout().get(id);
        require(engine && (check.network().sample(engine->at).pos - startPos[id]).length() > 5,
                "a running engine did not move");
    }
    require(underTower && overTower, "trains must pass both through and over the tower");
    require(throughTunnel, "ground train must use the hill tunnel");
    std::cout << "Grand Tour: " << b.placed.size() << " rail pieces, " << finalGraph.links().size()
              << " links, " << struts << " struts, " << b.layout.objects.size() << " objects"
              << (overHill ? "" : " (hill upper stub left for the player)") << "\n";

    const char* outPath = argc > 1 ? argv[1] : "GrandTour.bin";
    std::ofstream out(outPath, std::ios::binary);
    require(out.good(), "cannot open output file");
    out.write(reinterpret_cast<const char*>(payload.data()), static_cast<std::streamsize>(payload.size()));
    require(out.good(), "failed writing the payload");
    std::cout << "Wrote " << payload.size() << " bytes to " << outPath << "\n";
    return 0;
}
