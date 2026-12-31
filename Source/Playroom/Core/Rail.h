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
// Parallel forks align with both Grand Central platforms. Concentric bends
// preserve that separation all the way around a corner.
inline constexpr double laneSpacing = 2 * halfRun;
inline constexpr double outerRadius = curveRadius + laneSpacing, tightRadius = shortRun;
inline constexpr double railWidth = 8., railRise = 12., railGauge = 4.8, railTop = 1.5, bedTop = .7;
// Older saves and example layouts are on the original 10 cm grid. New
// moulds use distinct save keys so both sets can coexist without moving joints.
namespace metric {
inline constexpr double module = 7.62, straight = 2 * module, extra = 3 * module;
inline constexpr double rise = 10.2, run = 5 * module, summit = 2 * rise;
inline constexpr double rampRun = run + module;
inline constexpr double extensionRun = 8 * module;
inline constexpr double plinth = 3 * (railRise - rise);
// Provisional centreline radii, independent of the measured straight lengths.
inline constexpr double standardRadius = 15.24, jumboRadius = 22.86;
inline constexpr double verticalScale = rise / railRise;
inline constexpr double vehicleScale = .82; // leave clearance for the underside of the deck
} // namespace metric

// Save keys predate the mixed-size catalogue. Both finishes share every length.
struct StraightSize {
    const char* key;
    double run;
    const char* name;
};
inline constexpr StraightSize straightSizes[]{
    {"metric.short", metric::module, "Short straight"},         {"half", halfRun, "Half straight"},
    {"metric.standard", metric::straight, "Standard straight"}, {"short", shortRun, "Medium straight"},
    {"metric.extra", metric::extra, "Long straight"},           {"long", longRun, "Extra-long straight"},
};
inline const StraightSize* straightSize(const std::string& profile) {
    for (const auto& size : straightSizes) {
        if (profile == size.key) {
            return &size;
        }
    }
    return nullptr;
}

inline bool isPlinth(const std::string& key) {
    return key == "metric.plinth" || key == "metric.plinth.gray";
}
inline const char* plinthFor(const std::string& strut) {
    return strut == "strut" || strut == "metric.strut" ? "metric.plinth.gray" : "metric.plinth";
}
inline bool isStrut(const std::string& key) {
    return key == "strut" || key == "support" || key == "metric.strut" || key == "metric.support" || isPlinth(key);
}
inline bool alpineCurl(const std::string& key) {
    return key == "alpine.curl" || key == "alpine.end";
}
inline bool isTower(const std::string& key) {
    return key == "tower" || key == "metric.tower";
}
inline bool alpineLodge(const std::string& key) {
    return key == "alpine.lodge" || key == "alpine.tray";
}
inline bool centeredSummit(const std::string& key) {
    return key == "mountain.peak" || key == "mountain.loaded";
}
inline bool mountainStop(const std::string& key) {
    return key == "mountain.buffer" || key == "mountain.stop";
}
inline bool classicMountain(const std::string& key) {
    return centeredSummit(key) || key == "mountain.base" || key == "mountain.tray";
}
inline bool mountainBase(const std::string& key) {
    return classicMountain(key) || alpineLodge(key);
}
inline bool cargoTruck(const std::string& key) {
    return key == "alpine.truck" || key == "alpine.empty";
}
inline bool carriesCrate(const std::string& key) {
    return key == "alpine.truck" || key == "alpine.tray" || key == "mountain.tray" || key == "mountain.loaded";
}
inline const char* cargoState(const std::string& key, bool loaded) {
    if (cargoTruck(key)) {
        return loaded ? "alpine.truck" : "alpine.empty";
    }
    if (alpineLodge(key)) {
        return loaded ? "alpine.tray" : "alpine.lodge";
    }
    if (centeredSummit(key)) {
        return loaded ? "mountain.loaded" : "mountain.peak";
    }
    return loaded ? "mountain.tray" : "mountain.base";
}
inline bool floorStructure(const std::string& key) {
    return isTower(key) || alpineCurl(key) || key == "alpine.hill" || mountainBase(key);
}
inline bool floorRamp(const std::string& key) {
    return key == "ramp.floor" || key == "gray.ramp.floor";
}
inline bool groundOnly(const std::string& key) {
    return floorStructure(key) || floorRamp(key);
}
// The puzzle socket stays flat. Ease the running surface down to the boards
// over the rest of the mould. The graph measures this short run in plan.
inline constexpr double floorRampRun = halfRun, floorRampSocket = 2.5;
inline double rampFraction(double x) {
    return std::clamp((x - floorRampSocket) / (floorRampRun - floorRampSocket), 0., 1.);
}
inline double rampScale(double x) {
    const double t = rampFraction(x);
    return 1 - t * t * (3 - 2 * t);
}
inline double rampSlope(double x) {
    const double t = rampFraction(x);
    return -6 * t * (1 - t) / (floorRampRun - floorRampSocket);
}
inline double levelHeight(const std::string& key) {
    if (isPlinth(key)) {
        return metric::plinth;
    }
    return key.starts_with("metric.") || key.starts_with("alpine.") ? metric::rise : railRise;
}
inline std::string mouldKey(const std::string& key) {
    return key.starts_with("metric.") ? key.substr(7) : key;
}
inline constexpr double railHeadWidth = .65, railHeadHeight = railTop - bedTop;
std::string legacyKey(const std::string& key);
std::string railFamily(const std::string& key);
// Gray moulds use standard ports and routes, with their own catalogue and save keys.
std::string railProfile(const std::string& key);
inline constexpr double cityCrossingX = halfRun;
inline bool fittedStation(const std::string& key) {
    return key == "grand.station" || key == "metric.grand.station";
}
inline const char* stationHall(const std::string& key) {
    return key.starts_with("metric.") ? "metric.grand.hall" : "grand.hall";
}
inline bool grandStation(const std::string& key) {
    return fittedStation(key) || key == "grand.hall" || key == "metric.grand.hall";
}
inline bool cityLandmark(const std::string& key) {
    return key == "city" || grandStation(key);
}
inline bool builtInVehicle(const std::string& key) {
    return key == "engine" || key == "car" || key == "express" || key == "coach" || key == "silver.engine" ||
           key == "silver.coach" || cargoTruck(key);
}
inline bool grayTrack(const std::string& key) {
    return key == "city" || (key.starts_with("gray.") && railProfile(key) != key);
}
inline constexpr double trainClearance = 9.1;                // vehicle headroom in the room and beneath bridges
inline constexpr double columnOffset = railWidth / 2 + 3.45; // clear the lower track's guardrails
inline constexpr double towerTop = 2 * railRise, towerHeight = towerTop + 28.4;
inline constexpr double towerHalfSpan = halfRun, archHalfWidth = 5.5, archHalfDepth = 8.5;
inline constexpr double suspensionInset = 6;
inline constexpr double curlBuffer = 8.5; // keep the end of the vehicle clear of the ground stop
inline constexpr double mountainRise = 3 * railRise;
// Keep both the mountain and the end of the buffer in place. The new
// ramp takes over the first half of the former 32 cm terminal.
inline constexpr double summitSpan = 32., summitInset = summitSpan / 2, summitBuffer = 8.;
inline double summitHeight(const std::string& key) {
    return alpineLodge(key) ? metric::summit : mountainRise;
}
inline Vec3 summitOffset(const std::string& key) {
    return {centeredSummit(key) ? summitInset : 0., 0, summitHeight(key)};
}
// The single ramp and the original two-piece climb both start on the arch.
// Keep the old upper section at its saved height for existing layouts.
inline double mountainFoot(const std::string& key) {
    if (key == "alpine.ridge" || key == "alpine.summit" || key == "alpine.approach") {
        return metric::rise;
    }
    return key == "alpine.extension" ? metric::summit : 0.;
}
inline bool mountainRamp(const std::string& key) {
    return mountainFoot(key) > 0 || key == "alpine.ramp" || key == "mountain.ramp" ||
           railFamily(key) == "incline.mountain";
}
inline bool tunnelHill(const std::string& key) {
    return key == "hill.straight" || key == "hill.curve" || key == "legacy.hill.curve" ||
           key == "metric.hill.straight" || key == "metric.hill.curve";
}
inline bool selectablePaths(const std::string& key) {
    const auto profile = railProfile(key);
    return isTower(key) || profile == "crossing" || profile == "crossing.compact" || tunnelHill(key) ||
           cityLandmark(key) || profile == "fork.t" || profile == "fork.three";
}
inline bool isSuspension(const std::string& key) {
    return key == "bridge.red" || key == "bridge.blue" || key == "bridge.rainbow" || key == "metric.bridge.red" ||
           key == "metric.bridge.blue" || key == "metric.bridge.rainbow";
}
inline bool isBridge(const std::string& key) {
    return key == "bridge" || key == "metric.bridge" || isSuspension(key);
}
inline std::array<double, 2> bridgeBearings(const std::string& key, double length) {
    const double inset = isSuspension(key) ? suspensionInset : 1.5;
    return {inset, length - inset};
}
inline bool plainCurve(const std::string& key) {
    const auto profile = railProfile(key);
    return profile == "metric.curve" || profile == "metric.jumbo" || profile == "curve" ||
           profile == "curve.tight.90" || profile == "curve.90" || profile == "curve.long.45" ||
           profile == "curve.long.90";
}
inline bool isTee(const std::string& key) {
    return key == "fork.t" || key == "gray.fork.t";
}
inline bool isThreeWay(const std::string& key) {
    return key == "fork.three" || key == "gray.fork.three";
}
// Three independent two-position levers on a T, one selector on a fork.
inline int switchSettings(const std::string& key) {
    return isTee(key) ? 8 : isThreeWay(key) ? 3 : 2;
}
inline constexpr const char* forkRoutes[]{"Straight", "Left", "Right"};
inline bool hasRaisedVariant(const std::string& key) {
    const auto profile = railProfile(key);
    return straightSize(profile) || plainCurve(profile);
}
inline bool isIncline(const std::string& key) {
    return mountainRamp(key) || key == "metric.incline" || key == "metric.left" || key == "metric.right" ||
           alpineCurl(key) || key == "incline" || key == "incline.left" || key == "incline.right" ||
           key == "legacy.incline.left" || key == "legacy.incline.right";
}

inline bool canFlipTrack(const std::string& key) {
    return plainCurve(key) || (isIncline(key) && !alpineCurl(key) && railFamily(key) != "incline.mountain");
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
    static Path turn(int from, int to, Vec3 start, double heading, double sweep, double rise = 0, double lead = 0,
                     double radius = curveRadius);
    Sample sample(double distance) const;
    void offsetHeight(double z) {
        for (auto& point : controls) {
            point.z += z;
        }
    }

  private:
    friend bool registerRail(RailDef def);
    Path(int from, int to);
    // A zero sweep denotes a cubic (including custom Data Asset tracks).
    double heading = 0, sweep = 0, rise = 0, lead = 0, radius = curveRadius;
    Sample onTurn(double fraction) const;
    std::array<Vec3, 4> controls{};
    std::array<double, 65> arc{};
    Vec3 point(double t) const;
};

struct RailDef {
    std::string key;
    std::vector<Port> ports;
    std::vector<Path> paths;
    int switchPort = -1; // primary facing entry, or -1 for fixed routes
    double bufferLength = 0;
};
// Return the selected path at a facing entry, or -1 for an unambiguous entrance.
// A T has a separate point setting for each of its three approaches.
int routeAt(const RailDef& def, int entry, int branch);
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
