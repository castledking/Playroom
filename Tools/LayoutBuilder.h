#pragma once
#include "Sandbox.h"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>

namespace example {
using namespace play;
[[noreturn]] inline void fail(const std::string& what) {
    std::cerr << "Example layout: " << what << "\n";
    std::exit(1);
}
inline void require(bool ok, const std::string& what) {
    if (!ok) {
        fail(what);
    }
}
inline bool near(Vec3 a, Vec3 b, double tol = 1e-6) {
    return (a - b).length() < tol;
}

// A free socket in the world: where the next piece must mate, and which way
// that socket faces out of the already-placed piece.
struct Socket {
    Vec3 pos;
    double outwardYaw = 0;
};
inline Socket socketOf(const Piece& piece, int port) {
    const Port& p = rails().at(piece.key).ports.at(port);
    return {piece.pose.world(p.pos), piece.pose.yaw + p.yaw};
}
// Pose that mates this piece's local port onto the free socket.
inline Pose attach(const std::string& key, int port, Socket socket) {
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
                                std::to_string(pose.pos.y) + "," + std::to_string(pose.pos.z) + ") yaw " +
                                std::to_string(pose.yaw));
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

inline Cursor behind(const Graph& graph, Cursor at, double distance) {
    require(graph.advance(at, -distance), "could not step back for a carriage");
    return at;
}
} // namespace example
