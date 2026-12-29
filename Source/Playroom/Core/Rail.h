#pragma once

#include "Math3.h"
#include <array>
#include <map>
#include <optional>
#include <set>

namespace play {
// The smallest straight is one module. A right-angle bend advances one
// long straight on both axes. Dimensions are in Playroom centimetres.
inline constexpr double halfRun = 10., shortRun = 2 * halfRun, longRun = 2 * shortRun;
inline constexpr double curveRadius = longRun, curveDegrees = 45.;
inline constexpr double railWidth = 8., railRise = 12., railGauge = 4.8, railTop = 1.5, bedTop = .7;
inline constexpr double railHeadWidth = .65, railHeadHeight = railTop - bedTop;
std::string legacyKey(const std::string& key);
std::string railFamily(const std::string& key);
// Gray moulds use standard ports and routes, with their own catalogue and save keys.
std::string railProfile(const std::string& key);
inline constexpr double cityCrossingX = halfRun;
inline bool cityLandmark(const std::string& key) {
    return key == "city" || key == "grand.station";
}
inline bool grayTrack(const std::string& key) {
    return key == "city" || (key.starts_with("gray.") && railProfile(key) != key);
}
inline constexpr double trainClearance = 10.75;              // vehicle headroom in the room and beneath bridges
inline constexpr double columnOffset = railWidth / 2 + 3.45; // clear the lower track's guardrails
inline constexpr double towerHeight = railRise + 40.4;
inline constexpr double towerHalfSpan = halfRun, archHalfWidth = 5.5, archHalfDepth = 8.5;
inline constexpr double suspensionInset = 6;
inline constexpr double mountainRise = 3 * railRise;
inline bool tunnelHill(const std::string& key) {
    return key == "hill.straight" || key == "hill.curve" || key == "legacy.hill.curve";
}
inline bool selectablePaths(const std::string& key) {
    const auto profile = railProfile(key);
    return key == "tower" || profile == "crossing" || profile == "crossing.compact" || tunnelHill(key) ||
           cityLandmark(key);
}
inline bool isSuspension(const std::string& key) {
    return key == "bridge.red" || key == "bridge.blue";
}
inline bool isBridge(const std::string& key) {
    return key == "bridge" || isSuspension(key);
}
inline std::array<double, 2> bridgeBearings(const std::string& key, double length) {
    const double inset = isSuspension(key) ? suspensionInset : 1.5;
    return {inset, length - inset};
}
inline bool hasRaisedVariant(const std::string& key) {
    const auto profile = railProfile(key);
    return profile == "half" || profile == "short" || profile == "long" || profile == "curve";
}
inline bool isIncline(const std::string& key) {
    return key == "incline" || key == "incline.left" || key == "incline.right" || key == "incline.mountain" ||
           key == "legacy.incline.left" || key == "legacy.incline.right" || key == "legacy.incline.mountain";
}

inline bool canFlipTrack(const std::string& key) {
    return railProfile(key) == "curve" || (isIncline(key) && railFamily(key) != "incline.mountain");
}

// Ports are at track bed height, facing out of the piece. Ramps ease to a
// horizontal tangent at both ends so adjoining pieces need no pitch adjustment.
struct Port {
    Vec3 pos;
    double yaw;
    std::string type = "standard";
};
struct Sample {
    Vec3 pos;
    Vec3 tangent;
};
enum class Traffic { Both, FromTo, ToFrom };
struct RailDef;

struct Path {
    int from, to; // socket indices, -1 for a buffer stop
    double length;
    Traffic traffic;

    Path(int start, int end, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Traffic allowed = Traffic::Both);
    static Path turn(int from, int to, Vec3 start, double heading, double sweep, double rise = 0, double lead = 0);
    Sample sample(double distance) const;

  private:
    friend bool registerRail(RailDef def);
    Path(int from, int to);
    // A zero sweep denotes a cubic (including custom Data Asset tracks).
    double heading = 0, sweep = 0, rise = 0, lead = 0;
    Sample onTurn(double fraction) const;
    std::array<Vec3, 4> controls{};
    std::array<double, 65> arc{};
    Vec3 point(double t) const;
};

struct RailDef {
    std::string key;
    std::vector<Port> ports;
    std::vector<Path> paths;
    int switchPort = -1; // select Piece::branch here, trailing entrances take their own path
    double bufferLength = 0;
};
const std::map<std::string, RailDef>& rails();
// Register before creating sessions, on the game thread. Repeating the
// identical definition is safe across PIE runs. Replacements are rejected so
// live graph nodes can always reference immutable, stable definitions.
bool registerRail(RailDef def);

struct Piece {
    Id id;
    std::string key;
    Pose pose;
    int branch = 0;
};
struct Cursor {
    Id id = 0;
    int path = 0;
    double distance = 0;
    int facing = 1;
};
struct Link {
    Id a;
    int portA;
    Id b;
    int portB;
};
struct Snap {
    Pose pose;
    int connections = 0;
    bool valid = false;
};

class Graph {
  public:
    void build(const std::vector<Piece>& pieces);
    const std::vector<Link>& links() const { return edges; }
    // All physically joined pieces, regardless of the current switch settings.
    std::set<Id> connected(std::vector<Id> seeds) const;
    // Ignores the candidate's old position. Radius zero validates an exact pose.
    Snap snap(const Piece& candidate, double radius = 12) const;
    // Select on the view ray before projecting a held track onto the floor.
    std::optional<Port> aimedPort(Vec3 origin, Vec3 direction, double range, Id skip, const std::string& type,
                                  std::optional<double> height) const;
    std::optional<Cursor> nearest(Vec3 point, double radius = 10) const;
    Sample sample(Cursor at) const; // tangent includes facing
    // Signed distance. A coupled vehicle follows the path of its neighbor
    // ahead in the direction of travel when entering an occupied turnout.
    bool advance(Cursor& at, double distance, const Cursor* guide = nullptr) const;
    bool valid(Cursor at) const;

  private:
    struct Socket {
        Port port;
        Id neighbor = 0;
        int entry = -1;
    };
    struct Strip {
        std::array<Vec3, 4> corners;
        double bottom, top;
        bool overlaps(const Strip& other) const;
    };
    struct Node {
        Piece piece;
        const RailDef* def;
        std::vector<Socket> sockets;
        std::vector<Strip> strips;
        Vec3 low, high;
        Node(const Piece& part, const RailDef& definition);
        bool within(Vec3 p, double radius) const;
    };
    std::map<Id, Node> nodes;
    std::vector<Link> edges;
    Snap inspect(const Piece& part, const RailDef& def) const;
};
} // namespace play
