#include "Rail.h"

namespace play {
namespace {
constexpr double seam = 0.001; // centimetres and degrees
constexpr double oldRadius = 38.;
constexpr const char* grayProfiles[]{"half",          "short",           "long",           "curve",
                                     "left",          "right",           "crossing",       "crossing.compact",
                                     "stop",          "curve.90",        "curve.long.45",  "curve.long.90",
                                     "fork.left",     "fork.right",      "fork.t",         "fork.y",
                                     "parallel.left", "parallel.right",  "curve.tight.90", "fork.three",
                                     "metric.short",  "metric.standard", "metric.extra",   "metric.curve",
                                     "metric.jumbo"};
bool changedFamily(const std::string& key) {
    return key == "curve" || key == "left" || key == "right" || key == "hill.curve" || key == "incline.left" ||
           key == "incline.right" || key == "incline.mountain";
}
bool finiteVector(Vec3 p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}
bool compatible(const Port& a, const Port& b) {
    return a.type != "capped" && a.type == b.type && std::abs(std::remainder(a.yaw - b.yaw + 180., 360.)) <= seam;
}
bool permits(const Path& path, int direction) {
    return path.traffic == Traffic::Both ||
           (direction > 0 ? path.traffic == Traffic::FromTo : path.traffic == Traffic::ToFrom);
}
Path line(int from, int to, Vec3 a, Vec3 b) {
    return {from, to, a, a + (b - a) * (1. / 3), a + (b - a) * (2. / 3), b};
}
RailDef straight(const std::string& key, double run, double rise = 0, double easing = 1. / 3) {
    const Vec3 end{run, 0, rise};
    return {key, {{{}, 180}, {end, 0}}, {{0, 1, {}, {run * easing, 0, 0}, {run * (1 - easing), 0, rise}, end}}};
}
// Derive sockets from the same curve the train and the mesh follow.
void appendBend(RailDef& result, double sweep, double rise, double lead, double radius) {
    const int exit = int(result.ports.size());
    auto path = Path::turn(0, exit, {}, 0, sweep, rise, lead, radius);
    result.ports.push_back({path.sample(path.length).pos, sweep, "standard"});
    result.paths.push_back(path);
}
RailDef bend(const std::string& key, double sweep, double rise = 0, double radius = curveRadius) {
    RailDef result{key, {{{}, 180}}, {}};
    appendBend(result, sweep, rise, 0, radius);
    return result;
}
RailDef turnout(const std::string& key, double side, bool compact) {
    auto result = straight(key, compact ? shortRun : longRun);
    result.switchPort = 0;
    appendBend(result, side * (compact ? 90 : curveDegrees), 0, compact ? 0 : halfRun,
               compact ? tightRadius : curveRadius);
    return result;
}
RailDef split(const std::string& key) {
    const bool tee = isTee(key);
    // The centre exit reaches a compact crossing one long straight away.
    // Leave the Y's two outside socket poses and the shared lead unchanged.
    RailDef result = isThreeWay(key) ? straight(key, longRun) : RailDef{key, {{{}, 180}}, {}};
    result.switchPort = 0;
    for (double side : {-1., 1.}) {
        appendBend(result, side * (tee ? 90 : curveDegrees), 0, tee ? 0 : halfRun,
                   tee ? tightRadius : curveRadius);
    }
    if (tee) {
        result.paths.push_back(line(1, 2, result.ports[1].pos, result.ports[2].pos));
    }
    return result;
}
RailDef parallelFork(const std::string& key, double side) {
    auto result = straight(key, longRun);
    result.switchPort = 0;
    // A symmetric S with parallel endpoint tangents and a smooth inflection.
    const Vec3 end{longRun, side * laneSpacing};
    const Vec3 handle{longRun * .42, 0};
    result.ports.push_back({end, 0});
    result.paths.emplace_back(0, 2, Vec3{}, handle, end - handle, end);
    return result;
}

// Keep the original control points and distance tables for v1/v2 layouts.
// Their saved edges and cursors depend on the exact old cubic approximations.
RailDef oldBend(const std::string& key, double side, bool turnout) {
    // Cubic circular-arc approximation with exact endpoints and endpoint tangents.
    const double lead = turnout ? halfRun : 0;
    const double angle = 45 * side, handle = 4. / 3 * oldRadius * std::tan(rad(45. / 4));
    const Vec3 end{lead + oldRadius * std::sin(rad(45)), side * oldRadius * (1 - std::cos(rad(45))), 0};
    RailDef result = turnout ? straight(key, longRun) : RailDef{key, {{{}, 180}}, {}};
    const int exitPort = static_cast<int>(result.ports.size());
    result.ports.push_back({end, angle});
    result.paths.emplace_back(0, exitPort, Vec3{}, Vec3{lead + handle, 0, 0},
                              end - Vec3{handle, 0, 0}.rotated(angle), end);
    if (turnout) {
        result.switchPort = 0;
    }
    return result;
}

RailDef oldClimb(const std::string& key, double angle, double rise) {
    const double side = angle < 0 ? -1 : 1;
    const double handle = 4. / 3 * oldRadius * std::tan(rad(std::abs(angle) / 4));
    const Vec3 end{oldRadius * std::sin(rad(std::abs(angle))), side * oldRadius * (1 - std::cos(rad(angle))),
                   rise};
    return {key,
            {{{}, 180}, {end, angle, "standard"}},
            {{0, 1, {}, {handle, 0, 0}, end - Vec3{handle, 0, 0}.rotated(angle), end}}};
}

RailDef compactCrossing(const std::string& key, double z) {
    const double half = towerHalfSpan;
    const Vec3 a{half, -half, z}, b{half, half, z}, c{0, 0, z}, d{2 * half, 0, z};
    return {key, {{a, -90}, {b, 90}, {c, 180}, {d, 0}}, {line(0, 1, a, b), line(2, 3, c, d)}};
}

RailDef overpass(const std::string& key, bool legacy = false) {
    RailDef result = straight(key, shortRun);
    const double half = shortRun / 2;
    if (key == "hill.curve") {
        // A standard 45 degree curve centred over the lower tunnel.
        const double radius = legacy ? oldRadius : curveRadius;
        const double x = half - radius * (1 - std::cos(rad(curveDegrees / 2)));
        const double y = radius * std::sin(rad(curveDegrees / 2));
        const Vec3 a{x, -y, railRise}, b{x, y, railRise};
        const double start = 90 - curveDegrees / 2, end = 90 + curveDegrees / 2;
        result.ports.push_back({a, start - 180});
        result.ports.push_back({b, end});
        if (legacy) {
            const double handle = 4. / 3 * oldRadius * std::tan(rad(45. / 4));
            result.paths.emplace_back(2, 3, a, a + Vec3{handle, 0}.rotated(start),
                                      b - Vec3{handle, 0}.rotated(end), b);
        } else {
            result.paths.push_back(Path::turn(2, 3, a, start, curveDegrees));
        }
    } else {
        result.ports.push_back({{half, -half, railRise}, -90});
        result.ports.push_back({{half, half, railRise}, 90});
        result.paths.push_back(line(2, 3, result.ports[2].pos, result.ports[3].pos));
    }
    return result;
}
} // namespace

std::string legacyKey(const std::string& key) {
    return changedFamily(key) ? "legacy." + key : key;
}
std::string railFamily(const std::string& key) {
    return key.starts_with("legacy.") && changedFamily(key.substr(7)) ? key.substr(7) : key;
}
std::string railProfile(const std::string& key) {
    if (key.starts_with("gray.")) {
        const auto profile = key.substr(5);
        if (std::find(std::begin(grayProfiles), std::end(grayProfiles), profile) != std::end(grayProfiles)) {
            return profile;
        }
    }
    return railFamily(key);
}

Path::Path(int start, int end) : from(start), to(end), length(0), traffic(Traffic::Both) {}

Path Path::turn(int from, int to, Vec3 start, double heading, double sweep, double rise, double lead,
                double radius) {
    Path path(from, to);
    if (!finiteVector(start) || !std::isfinite(heading) || !std::isfinite(sweep) || sweep == 0 ||
        !std::isfinite(rise) || !std::isfinite(lead) || lead < 0 || !std::isfinite(radius) || radius <= 0) {
        return path;
    }
    // A circular path uses a single origin. Keep the unused cubic handles
    // there too so a height offset translates the entire control array.
    path.controls.fill(start);
    path.heading = heading;
    path.sweep = sweep;
    path.rise = rise;
    path.lead = lead;
    path.radius = radius;
    const double run = radius * std::abs(rad(sweep));
    path.length = lead + run;
    if (rise == 0) {
        for (size_t i = 1; i < path.arc.size(); ++i) {
            path.arc[i] = path.length * (double(i) / (path.arc.size() - 1));
        }
    } else {
        // Integrate the 3D speed along an exact circle with smoothstep height.
        // Horizontal travel is independent of the grade and number of panels.
        auto speed = [&](double t) { return std::hypot(run, 6 * rise * t * (1 - t)); };
        const double step = 1. / (path.arc.size() - 1);
        path.arc[0] = lead;
        for (size_t i = 1; i < path.arc.size(); ++i) {
            const double t = i * step;
            path.arc[i] = path.arc[i - 1] + step / 6 * (speed(t - step) + 4 * speed(t - step / 2) + speed(t));
        }
        path.length = path.arc.back();
    }
    return path;
}

Sample Path::onTurn(double t) const {
    const double angle = rad(std::abs(sweep)) * t;
    const double side = sweep < 0 ? -1 : 1;
    const double dz = 6 * rise * t * (1 - t);
    const Vec3 offset{lead + radius * std::sin(angle), side * radius * (1 - std::cos(angle)),
                      rise * t * t * (3 - 2 * t)};
    const Vec3 tangent{std::cos(angle), side * std::sin(angle), dz / (radius * std::abs(rad(sweep)))};
    return {controls.front() + offset.rotated(heading), tangent.rotated(heading).unit()};
}

Vec3 Path::point(double t) const {
    const double u = 1 - t;
    return controls[0] * (u * u * u) + controls[1] * (3 * u * u * t) + controls[2] * (3 * u * t * t) +
           controls[3] * (t * t * t);
}
Path::Path(int start, int end, Vec3 a, Vec3 b, Vec3 c, Vec3 d, Traffic allowed)
    : from(start), to(end), length(0), traffic(allowed), controls{a, b, c, d} {
    Vec3 previous = a;
    for (size_t i = 1; i < arc.size(); ++i) {
        const Vec3 next = point(double(i) / (arc.size() - 1));
        length += (next - previous).length();
        arc[i] = length;
        previous = next;
    }
}
Sample Path::sample(double distance) const {
    // Arc length preserves the requested travel distance even where the
    // control points of a turnout or ramp are spaced unevenly.
    if (!(length > 0)) {
        return {controls.front(), {}};
    }
    distance = std::clamp(distance, 0., length);
    if (sweep != 0) {
        if (distance <= lead) {
            const auto direction = Vec3{1, 0, 0}.rotated(heading);
            return {controls[0] + direction * distance, direction};
        }
        if (rise == 0) {
            return onTurn((distance - lead) / (length - lead));
        }
    }
    const auto it = std::lower_bound(arc.begin() + 1, arc.end(), distance);
    const size_t i = static_cast<size_t>(it - arc.begin());
    const double fraction = (distance - arc[i - 1]) / (arc[i] - arc[i - 1]);
    const double t = (i - 1 + fraction) / (arc.size() - 1), u = 1 - t;
    if (sweep != 0) {
        return onTurn(t);
    }
    const Vec3 tangent = (controls[1] - controls[0]) * (u * u) + (controls[2] - controls[1]) * (2 * u * t) +
                         (controls[3] - controls[2]) * (t * t);
    return {point(t), tangent.unit()};
}

namespace {
std::map<std::string, RailDef>& registry() {
    static auto defs = [] {
        std::map<std::string, RailDef> result;
        auto add = [&](RailDef def) { result.emplace(def.key, std::move(def)); };
        add(straight("half", halfRun));
        add(straight("short", shortRun));
        add(straight("long", longRun));
        add(straight("bridge", longRun));
        add(straight("bridge.red", longRun));
        add(straight("bridge.blue", longRun));
        add(straight("bridge.rainbow", longRun));
        add(straight("station", longRun));
        add(straight("incline", longRun, railRise));
        add(bend("incline.left", -2 * curveDegrees, railRise));
        add(bend("incline.right", 2 * curveDegrees, railRise));
        add(bend("incline.mountain", 4 * curveDegrees, mountainRise));
        add({"mountain",
             {{{0, 0, mountainRise}, 180}},
             {line(0, -1, {0, 0, mountainRise}, {24, 0, mountainRise})},
             -1,
             8});
        add(bend("curve", curveDegrees));
        add(bend("curve.90", 90));
        add(bend("curve.tight.90", 90, 0, tightRadius));
        add(bend("curve.long.45", curveDegrees, 0, outerRadius));
        add(bend("curve.long.90", 90, 0, outerRadius));
        add(turnout("left", -1, false));
        add(turnout("right", 1, false));
        add(turnout("fork.left", -1, true));
        add(turnout("fork.right", 1, true));
        add(split("fork.y"));
        add(split("fork.three"));
        add(split("fork.t"));
        add(parallelFork("parallel.left", -1));
        add(parallelFork("parallel.right", 1));
        RailDef crossing = straight("crossing", longRun);
        const double half = longRun / 2;
        crossing.ports.push_back({{half, -half, 0}, -90});
        crossing.ports.push_back({{half, half, 0}, 90});
        crossing.paths.push_back(line(2, 3, crossing.ports[2].pos, crossing.ports[3].pos));
        add(std::move(crossing));
        // One line passes through the red portal. The cross street is in front of it.
        const Vec3 left{cityCrossingX, -half}, right{cityCrossingX, half};
        RailDef city = straight("city", longRun);
        city.ports.push_back({left, -90});
        city.ports.push_back({right, 90});
        city.paths.push_back(line(2, 3, left, right));
        add(std::move(city));
        // Two parallel platforms below an independent elevated through line.
        const Vec3 a{0, -halfRun}, b{longRun, -halfRun}, c{0, halfRun}, d{longRun, halfRun};
        const Vec3 e{half, -half, railRise}, f{half, half, railRise};
        add({"grand.station", {{a, 180}, {b, 0}, {c, 180}, {d, 0}, {e, -90}, {f, 90}},
             {line(0, 1, a, b), line(2, 3, c, d), line(4, 5, e, f)}});
        // Open portals use ordinary movable rails. Keep all original indices on
        // the bundled station until the player releases its two platform lines.
        add({"grand.hall", {{e, -90}, {f, 90}}, {line(0, 1, e, f)}});
        // Retain the middle diamond's original path and socket indices for saves.
        // The ground arch still spans an independent line.
        RailDef tower = compactCrossing("tower", railRise);
        const Vec3 topA{towerHalfSpan, -towerHalfSpan, towerTop}, topB{towerHalfSpan, towerHalfSpan, towerTop};
        tower.ports.push_back({topA, -90});
        tower.ports.push_back({topB, 90});
        tower.paths.push_back(line(4, 5, topA, topB));
        add(std::move(tower));
        add(compactCrossing("crossing.compact", 0));
        add(overpass("hill.straight"));
        add(overpass("hill.curve"));
        for (auto def : {oldBend("curve", 1, false), oldBend("left", -1, true), oldBend("right", 1, true),
                         oldClimb("incline.left", -90, railRise), oldClimb("incline.right", 90, railRise),
                         oldClimb("incline.mountain", 180, mountainRise), overpass("hill.curve", true)}) {
            def.key = legacyKey(def.key);
            add(std::move(def));
        }
        add({"stop", {{{}, 180}}, {line(0, -1, {}, {12, 0, 0})}, -1, 8});
        add(straight("metric.short", metric::module));
        add(straight("metric.standard", metric::straight));
        add(straight("metric.extra", metric::extra));
        add(bend("metric.curve", 90, 0, metric::standardRadius));
        add(bend("metric.jumbo", 90, 0, metric::jumboRadius));
        add(straight("metric.incline", metric::run, metric::rise));
        add(bend("metric.left", -90, metric::rise, metric::jumboRadius));
        add(bend("metric.right", 90, metric::rise, metric::jumboRadius));
        // Each horizontal route stays rigid. Its elevation changes without
        // disturbing the platform centres, path indices or arc distances.
        for (const auto* key : {"tower", "hill.curve", "hill.straight", "grand.station", "grand.hall", "bridge",
                                "bridge.red", "bridge.blue", "bridge.rainbow"}) {
            RailDef copy = result.at(key);
            copy.key = "metric." + copy.key;
            for (auto& path : copy.paths) {
                path.offsetHeight(path.sample(0).pos.z * (metric::verticalScale - 1));
            }
            for (auto& port : copy.ports) {
                port.pos.z *= metric::verticalScale;
            }
            add(std::move(copy));
        }
        // The flat tongue starts under the independent arch. A three-quarter
        // turn returns over it at one riser. Both poses share the same origin.
        for (bool capped : {false, true}) {
            RailDef curl{capped ? "alpine.end" : "alpine.curl", {{{}, 180, capped ? "capped" : "standard"}}, {}};
            appendBend(curl, -270, metric::rise, halfRun + metric::jumboRadius, metric::jumboRadius);
            add(std::move(curl));
        }
        const Vec3 lip{halfRun, -metric::jumboRadius, metric::rise}, crown{halfRun, halfRun, metric::rise};
        add({"alpine.hill", {{lip, -90}, {crown, 90}}, {line(0, 1, lip, crown)}});
        // The mountain is scenery. Any standard rail can use its summit shelf.
        // Shorter tangent handles flatten the peak grade without kinks at either joint.
        add(straight("alpine.ridge", metric::rampRun + summitInset, mountainRise - metric::rise, .2));
        add({"mountain.buffer",
             {{{}, 180}},
             {line(0, -1, {}, {summitSpan - summitInset - summitBuffer, 0, 0})},
             -1,
             summitBuffer});
        // Retain the earlier joints, slopes and stopping distances for saved trains.
        add(straight("alpine.summit", metric::rampRun, mountainRise - metric::rise, .2));
        add(straight("alpine.approach", metric::rampRun, metric::rise));
        add(straight("alpine.extension", metric::extensionRun, mountainRise - metric::summit));
        add(straight("alpine.ramp", metric::rampRun, metric::summit));
        add(straight("mountain.ramp", metric::rampRun, mountainRise));
        add({"mountain.stop", {{{}, 180}}, {line(0, -1, {}, {24, 0, 0})}, -1, 8});
        for (const char* profile : grayProfiles) {
            auto gray = result.at(profile);
            gray.key = "gray." + gray.key;
            add(std::move(gray));
        }
        return result;
    }();
    return defs;
}

bool identifier(const std::string& name) {
    return !name.empty() && name.size() <= 128 && std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' ||
               c == '-' || c == '_';
    });
}
bool inRange(Vec3 p) {
    return finiteVector(p) && std::abs(p.x) <= 1000 && std::abs(p.y) <= 1000 && p.z >= 0 && p.z <= 250;
}
bool sameVector(Vec3 a, Vec3 b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}
} // namespace

const std::map<std::string, RailDef>& rails() {
    return registry();
}

int routeAt(const RailDef& def, int entry, int branch) {
    if (entry < 0 || def.switchPort < 0) {
        return -1;
    }
    if (isTee(def.key) && entry < 3) {
        // Paths 0 and 1 fan out from the stem. Path 2 joins the two side arms.
        const bool alternate = (branch & (1 << entry)) != 0;
        return entry == 0 ? int(alternate) : alternate ? entry - 1 : 2;
    }
    return entry == def.switchPort ? branch : -1;
}

bool registerRail(RailDef def) {
    if (!identifier(def.key) || def.key.starts_with("bin.") || builtInVehicle(def.key) || isStrut(def.key) ||
        mountainBase(def.key) || def.key == "alpine.crate" || def.ports.empty() || def.ports.size() > 64 ||
        def.paths.empty() || def.paths.size() > 64 || def.switchPort < -1 ||
        def.switchPort >= static_cast<int>(def.ports.size()) ||
        (def.switchPort >= 0 && def.paths.size() != (isTee(def.key) || isThreeWay(def.key) ? 3 : 2)) ||
        !(def.bufferLength >= 0 && def.bufferLength <= 100)) {
        return false;
    }
    for (size_t i = 0; i < def.ports.size(); ++i) {
        const Port& port = def.ports[i];
        if (!identifier(port.type) || !inRange(port.pos) || !std::isfinite(port.yaw)) {
            return false;
        }
        for (size_t j = 0; j < i; ++j) {
            if ((def.ports[j].pos - port.pos).length() <= seam) {
                return false;
            }
        }
    }
    std::vector<int> users(def.ports.size());
    auto meets = [&](int index, Sample end, int sign) {
        if (index < 0 || index >= static_cast<int>(def.ports.size())) {
            return false;
        }
        ++users[index];
        const Port& port = def.ports[index];
        const Vec3 outward = Vec3{double(sign), 0, 0}.rotated(port.yaw);
        return (end.pos - port.pos).length() <= seam && (end.tangent - outward).length() < .001;
    };
    for (const Path& path : def.paths) {
        // A switch must span a full coupling plus one maximum simulation
        // step so that the leading car can guide a reversal on the points.
        if (def.switchPort >= 0 && path.length < 18) {
            return false;
        }
        if (path.from == path.to || path.to < -1 || !(path.length >= 1 && path.length <= 500) ||
            path.length != path.arc.back() ||
            (path.traffic != Traffic::Both && path.traffic != Traffic::FromTo &&
             path.traffic != Traffic::ToFrom) ||
            !std::all_of(path.controls.begin(), path.controls.end(), inRange)) {
            return false;
        }
        for (size_t i = 0; i < path.arc.size(); ++i) {
            if (i && path.arc[i] <= path.arc[i - 1]) {
                return false;
            }
            const Vec3 tangent = path.sample(path.arc[i]).tangent;
            if (!(tangent.x * tangent.x + tangent.y * tangent.y > .0001)) {
                return false;
            }
        }
        if (!meets(path.from, path.sample(0), -1) ||
            (path.to >= 0 && !meets(path.to, path.sample(path.length), 1))) {
            return false;
        }
    }
    for (int i = 0; i < static_cast<int>(users.size()); ++i) {
        const int expected = isTee(def.key) ? 2 : def.switchPort == i ? int(def.paths.size()) : 1;
        if (users[i] != expected) {
            return false;
        }
    }

    const auto found = rails().find(def.key);
    if (found == rails().end()) {
        registry().emplace(def.key, std::move(def));
        return true;
    }
    const RailDef& old = found->second;
    auto samePort = [](const Port& a, const Port& b) {
        return a.type == b.type && a.yaw == b.yaw && sameVector(a.pos, b.pos);
    };
    auto samePath = [](const Path& a, const Path& b) {
        return a.from == b.from && a.to == b.to && a.traffic == b.traffic && a.heading == b.heading &&
               a.sweep == b.sweep && a.rise == b.rise && a.lead == b.lead && a.radius == b.radius &&
               std::equal(a.controls.begin(), a.controls.end(), b.controls.begin(), sameVector);
    };
    return old.switchPort == def.switchPort && old.bufferLength == def.bufferLength &&
           std::equal(old.ports.begin(), old.ports.end(), def.ports.begin(), def.ports.end(), samePort) &&
           std::equal(old.paths.begin(), old.paths.end(), def.paths.begin(), def.paths.end(), samePath);
}

Graph::Node::Node(const Piece& part, const RailDef& definition)
    : piece(part), def(&definition), low(part.pose.pos), high(low) {
    for (const Port& port : def->ports) {
        sockets.push_back({{piece.pose.world(port.pos), piece.pose.yaw + port.yaw, port.type}});
    }
    auto crossSection = [&](Sample center) {
        const Vec3 left = Vec3{center.tangent.y, -center.tangent.x, 0}.unit() * (railWidth / 2);
        return std::array<Vec3, 2>{piece.pose.world(center.pos + left), piece.pose.world(center.pos - left)};
    };
    // Swept trapezoids have flat ends. Unlike distance-to-centre tests they
    // let adjacent pieces touch exactly at a seam without disabling collisions.
    for (const Path& path : def->paths) {
        auto previous = crossSection(path.sample(0));
        const int count = static_cast<int>(std::ceil(path.length / 3));
        const bool hasBuffer = path.to < 0 && def->bufferLength > 0;
        for (int i = 1; i <= count + (hasBuffer ? 1 : 0); ++i) {
            Sample section = path.sample(path.length * i / count);
            if (i > count) {
                section.pos = section.pos + section.tangent * def->bufferLength;
            }
            auto next = crossSection(section);
            strips.push_back({{previous[0], previous[1], next[1], next[0]},
                              std::min(previous[0].z, next[0].z),
                              std::max(previous[0].z, next[0].z)});
            for (Vec3 p : strips.back().corners) {
                low = {std::min(p.x, low.x), std::min(p.y, low.y), std::min(p.z, low.z)};
                high = {std::max(p.x, high.x), std::max(p.y, high.y), std::max(p.z, high.z)};
            }
            previous = next;
        }
    }
    // Reserve solid scenery between paths. The grade test already adds headroom
    // above a strip, so subtract it from the actual height of the structure.
    auto reserve = [&](double start, double end, double left, double right, double bottom, double height) {
        Strip building{{}, piece.pose.pos.z + bottom, piece.pose.pos.z + height - trainClearance};
        int i = 0;
        for (Vec3 p : {Vec3{start, left}, Vec3{start, right}, Vec3{end, right}, Vec3{end, left}}) {
            const Vec3 corner = piece.pose.world(p);
            building.corners[i++] = corner;
            low.x = std::min(low.x, corner.x);
            low.y = std::min(low.y, corner.y);
            high.x = std::max(high.x, corner.x);
            high.y = std::max(high.y, corner.y);
        }
        high.z = std::max(high.z, building.top);
        strips.push_back(building);
    };
    const double scale = levelHeight(def->key) / railRise;
    if (isTower(def->key)) {
        const double h = towerHalfSpan;
        // Only the two walls reach the floor. A curved bed can sweep through
        // the opening while its train still clears the underside of the deck.
        reserve(h - archHalfDepth, h + archHalfDepth, -h, -archHalfWidth, 0, towerHeight * scale);
        reserve(h - archHalfDepth, h + archHalfDepth, archHalfWidth, h, 0, towerHeight * scale);
        reserve(0, 2 * h, -h, h, (railRise - .74) * scale, towerHeight * scale);
    } else if (tunnelHill(def->key)) {
        reserve(0, shortRun, -shortRun / 2, shortRun / 2, 0, 24);
    } else if (def->key == "alpine.hill") {
        // Leave the lower passage open, including for the curl's floor tongue.
        reserve(4, 16, -20, -halfRun, 0, metric::rise);
        reserve(0, shortRun, -halfRun, -archHalfWidth, 0, 16);
        reserve(0, shortRun, archHalfWidth, halfRun, 0, 16);
    } else if (def->key == "mountain") {
        reserve(0, 36, -12, 22, 0, 60);
    } else if (def->key == "city") {
        reserve(16, 38, -18.5, 18.5, 0, 44);
    } else if (grandStation(def->key)) {
        reserve(2, 38, -18.5, -14.75, 0, 31.2);
        reserve(2, 38, 14.75, 18.5, 0, 31.2);
        reserve(2, 38, -14.75, 14.75, (railRise - 1.15) * scale, 31.2 * scale);
    } else if (def->key == "station") {
        // The platform extends to the sockets, but its canopy ends inboard.
        // Keep the opposite side free for a parallel line.
        reserve(0, longRun, railWidth / 2, 16, 0, 2.7);
        reserve(3, longRun - 3, railWidth / 2, 17.8, 12, 16.4);
    } else if (isBridge(def->key)) {
        // Match the two deck edges and individual posts in Toys.cpp. Never
        // reserve the optional piers underneath or the channel between posts.
        const bool suspended = isSuspension(def->key);
        if (mouldKey(def->key) == "bridge.rainbow") {
            reserve(longRun / 2 - 1.225, longRun / 2 + 1.225, -railWidth / 2, railWidth / 2, railRise, 18.5);
        }
        const auto ends = bridgeBearings(def->key, longRun);
        for (double sign : {-1., 1.}) {
            auto side = [&](double start, double end, double outer, double height) {
                const double inside = sign * railWidth / 2, outside = sign * outer;
                reserve(start, end, std::min(inside, outside), std::max(inside, outside), 0, height);
            };
            side(0, longRun, suspended ? 5.4 : 5.225, suspended ? .98 : 7.7);
            for (double x : {ends[0], longRun / 2, ends[1]}) {
                if (suspended) {
                    side(x - 1.7, x + 1.7, 6.4, 2.4);
                    side(x - 1.225, x + 1.225, 6.2, x == longRun / 2 ? 18.5 : 13.2);
                } else {
                    side(x - 1.15, x + 1.15, 5.45, 10.95);
                }
            }
        }
    }
}
bool Graph::Node::within(Vec3 p, double radius) const {
    return p.x >= low.x - radius && p.x <= high.x + radius && p.y >= low.y - radius && p.y <= high.y + radius &&
           p.z >= low.z - radius && p.z <= high.z + radius;
}
bool Graph::Strip::overlaps(const Strip& other) const {
    if (bottom - other.top >= trainClearance || other.bottom - top >= trainClearance) {
        return false;
    }
    auto separated = [](const Strip& a, const Strip& b) {
        // Corners wind clockwise. A complete separating edge on either
        // trapezoid means these two convex footprints don't overlap.
        for (size_t i = 0; i < 4; ++i) {
            const Vec3 start = a.corners[i], edge = a.corners[(i + 1) % 4] - start;
            const Vec3 normal{-edge.y, edge.x, 0};
            const double tolerance = -seam * normal.length();
            bool outside = true;
            for (Vec3 point : b.corners) {
                if ((point - start).dot(normal) < tolerance) {
                    outside = false;
                    break;
                }
            }
            if (outside) {
                return true;
            }
        }
        return false;
    };
    return !separated(*this, other) && !separated(other, *this);
}

void Graph::build(const std::vector<Piece>& pieces) {
    nodes.clear();
    edges.clear();
    for (const Piece& part : pieces) {
        const auto def = rails().find(part.key);
        if (part.id <= 0 || def == rails().end() || !finiteVector(part.pose.pos) ||
            !std::isfinite(part.pose.yaw)) {
            continue;
        }
        nodes.try_emplace(part.id, part, def->second);
    }
    // Index by X first and compare 3D distance before joining. Keep a
    // canonical link order for repeatable save snapshots regardless of input order.
    std::multimap<double, std::pair<Id, int>> open;
    for (auto& [id, node] : nodes) {
        for (int index = 0; index < static_cast<int>(node.sockets.size()); ++index) {
            Socket& socket = node.sockets[index];
            const double x = socket.port.pos.x;
            for (auto it = open.lower_bound(x - seam); it != open.end() && it->first <= x + seam; ++it) {
                const auto [otherId, otherIndex] = it->second;
                if (otherId == id) {
                    continue;
                }
                Socket& other = nodes.find(otherId)->second.sockets[otherIndex];
                if ((other.port.pos - socket.port.pos).length() > seam || !compatible(other.port, socket.port)) {
                    continue;
                }
                other.neighbor = id;
                other.entry = index;
                socket.neighbor = otherId;
                socket.entry = otherIndex;
                edges.push_back({otherId, otherIndex, id, index});
                open.erase(it);
                break;
            }
            if (!socket.neighbor) {
                open.emplace(x, std::make_pair(id, index));
            }
        }
    }
}

std::set<Id> Graph::connected(std::vector<Id> seeds) const {
    std::set<Id> result;
    while (!seeds.empty()) {
        const Id id = seeds.back();
        seeds.pop_back();
        const auto node = nodes.find(id);
        if (node == nodes.end() || !result.insert(id).second) {
            continue;
        }
        for (const auto& socket : node->second.sockets) {
            if (socket.neighbor) {
                seeds.push_back(socket.neighbor);
            }
        }
    }
    return result;
}

Snap Graph::inspect(const Piece& part, const RailDef& def) const {
    Snap result{part.pose};
    if (part.pose.pos.z < -seam || (floorStructure(part.key) && part.pose.pos.z > seam)) {
        return result;
    }
    const Node candidate(part, def);
    std::vector<bool> used(candidate.sockets.size());
    for (const auto& [id, node] : nodes) {
        if (id == part.id || candidate.low.x > node.high.x + seam || node.low.x > candidate.high.x + seam ||
            candidate.low.y > node.high.y + seam || node.low.y > candidate.high.y + seam ||
            candidate.low.z - node.high.z >= trainClearance || node.low.z - candidate.high.z >= trainClearance) {
            continue;
        }
        for (size_t i = 0; i < candidate.sockets.size(); ++i) {
            const Port& port = candidate.sockets[i].port;
            for (const Socket& other : node.sockets) {
                if ((other.port.pos - port.pos).length() > seam) {
                    continue;
                }
                if (used[i] || (other.neighbor && other.neighbor != part.id) || !compatible(port, other.port)) {
                    return result;
                }
                used[i] = true;
                ++result.connections;
            }
        }
        for (const Strip& a : candidate.strips) {
            for (const Strip& b : node.strips) {
                if (a.overlaps(b)) {
                    return result;
                }
            }
        }
    }
    result.valid = true;
    return result;
}

std::optional<Port> Graph::aimedPort(Vec3 origin, Vec3 direction, double range, Id skip, const std::string& type,
                                     std::optional<double> height) const {
    const Port* result = nullptr;
    double best = railWidth * .65;
    for (const auto& [id, node] : nodes) {
        if (id == skip) {
            continue;
        }
        for (const Socket& socket : node.sockets) {
            const Port& port = socket.port;
            if ((socket.neighbor && socket.neighbor != skip) || port.type != type ||
                (height && std::abs(port.pos.z - *height) > seam)) {
                continue;
            }
            // Use the visible bed, including its height above the socket plane.
            const Vec3 delta = port.pos + Vec3{0, 0, .7} - origin;
            const double depth = delta.dot(direction);
            if (depth < 0 || depth > range) {
                continue;
            }
            const double miss = (delta - direction * depth).length();
            if (miss < best) {
                best = miss;
                result = &port;
            }
        }
    }
    return result ? std::optional<Port>(*result) : std::nullopt;
}

Snap Graph::snap(const Piece& candidate, double radius) const {
    auto def = rails().find(candidate.key);
    if (def == rails().end() || !finiteVector(candidate.pose.pos) || !std::isfinite(candidate.pose.yaw) ||
        (floorStructure(candidate.key) && std::abs(candidate.pose.pos.z) > seam)) {
        return {candidate.pose};
    }
    struct Option {
        double score;
        Pose pose;
    };
    std::vector<Option> choices;
    if (radius > 0) {
        for (const Port& port : def->second.ports) {
            const Vec3 target = candidate.pose.world(port.pos);
            for (const auto& [id, node] : nodes) {
                if (id == candidate.id || !node.within(target, radius)) {
                    continue;
                }
                for (const Socket& socket : node.sockets) {
                    if ((socket.neighbor && socket.neighbor != candidate.id) || port.type == "capped" ||
                        port.type != socket.port.type) {
                        continue;
                    }
                    // A floor piece under the arch must not jump up to the deck,
                    // nor may a tower sink or rise to match a different level.
                    const double dz = std::abs(socket.port.pos.z - target.z);
                    if (dz >= metric::rise - seam ||
                        ((floorStructure(candidate.key) || floorStructure(node.piece.key)) && dz > seam)) {
                        continue;
                    }
                    const double distance = (socket.port.pos - target).length();
                    if (distance > radius + seam) {
                        continue;
                    }
                    const double yaw = std::remainder(socket.port.yaw + 180 - port.yaw, 360.);
                    const double turn = std::abs(std::remainder(yaw - candidate.pose.yaw, 360.));
                    choices.push_back({distance + turn * .05, {socket.port.pos - port.pos.rotated(yaw), yaw}});
                }
            }
        }
    }
    std::stable_sort(choices.begin(), choices.end(),
                     [](const Option& a, const Option& b) { return a.score < b.score; });
    if (choices.empty()) {
        return inspect(candidate, def->second);
    }
    Snap best;
    bool first = true;
    for (const Option& choice : choices) {
        Piece placed = candidate;
        placed.pose = choice.pose;
        const Snap result = inspect(placed, def->second);
        if (first || (result.valid && (!best.valid || result.connections > best.connections))) {
            best = result;
        }
        if (best.valid && best.connections == static_cast<int>(def->second.ports.size())) {
            break;
        }
        first = false;
    }
    return best;
}

bool Graph::valid(Cursor at) const {
    const auto node = nodes.find(at.id);
    if (node == nodes.end() || (at.facing != 1 && at.facing != -1)) {
        return false;
    }
    const auto& paths = node->second.def->paths;
    return at.path >= 0 && at.path < static_cast<int>(paths.size()) && at.distance >= 0 &&
           at.distance <= paths[at.path].length;
}
Sample Graph::sample(Cursor at) const {
    if (!valid(at)) {
        return {};
    }
    const Node& node = nodes.find(at.id)->second;
    const Sample local = node.def->paths[at.path].sample(at.distance);
    return {node.piece.pose.world(local.pos), local.tangent.rotated(node.piece.pose.yaw) * at.facing};
}
std::optional<Cursor> Graph::nearest(Vec3 point, double radius) const {
    std::optional<Cursor> result;
    for (const auto& [id, node] : nodes) {
        if (!node.within(point, radius)) {
            continue;
        }
        const Vec3 target = node.piece.pose.local(point);
        for (int index = 0; index < static_cast<int>(node.def->paths.size()); ++index) {
            const Path& path = node.def->paths[index];
            double nearestDistance = 0, best = (path.sample(0).pos - target).length();
            for (int i = 1; i <= 12; ++i) {
                const double step = path.length * i / 12;
                const double error = (path.sample(step).pos - target).length();
                if (error < best) {
                    best = error;
                    nearestDistance = step;
                }
            }
            // Project onto the tangent repeatedly, in arc-length units.
            for (int iteration = 0; iteration < 6; ++iteration) {
                const Sample p = path.sample(nearestDistance);
                nearestDistance = std::clamp(nearestDistance + (target - p.pos).dot(p.tangent), 0., path.length);
            }
            if (node.def->key == "alpine.end") {
                nearestDistance = std::max(curlBuffer, nearestDistance);
            }
            const double error = (path.sample(nearestDistance).pos - target).length();
            // Switch routes coincide throughout the lead. Honour the
            // selected points there, but keep a trailing leg selectable.
            const bool shared =
                result && result->id == id && node.def->switchPort >= 0 && std::abs(error - radius) < 1e-9;
            const int entry = nearestDistance < path.length / 2 ? path.from : path.to;
            if (shared ? index == routeAt(*node.def, entry, node.piece.branch)
                       : error < radius || (!result && error <= radius)) {
                result = Cursor{id, index, nearestDistance, path.traffic == Traffic::ToFrom ? -1 : 1};
                radius = error;
            }
        }
    }
    return result;
}

bool Graph::advance(Cursor& at, double distance, const Cursor* guide) const {
    if (!valid(at) || !std::isfinite(distance)) {
        return false;
    }
    const int sign = distance < 0 ? -1 : 1;
    double remaining = std::abs(distance);
    const Node* node = &nodes.find(at.id)->second;
    // For unusually large steps, detect repeated directed entrances and skip
    // complete laps. Ordinary frame updates allocate nothing.
    std::map<std::pair<Id, int>, double> visited;
    double traveled = 0;
    while (remaining > 0) {
        const Path& path = node->def->paths[at.path];
        const int direction = sign * at.facing;
        if (!permits(path, direction)) {
            return false;
        }
        const double start = node->def->key == "alpine.end" ? curlBuffer : 0.;
        const double available = direction > 0 ? path.length - at.distance : at.distance - start;
        if (remaining <= available) {
            at.distance = std::clamp(at.distance + direction * remaining, 0., path.length);
            return true;
        }
        at.distance = direction > 0 ? path.length : start;
        remaining -= available;
        traveled += available;
        const int exitPort = direction > 0 ? path.to : path.from;
        if (exitPort < 0) {
            return false;
        }
        const Socket& socket = node->sockets[exitPort];
        if (!socket.neighbor) {
            return false;
        }
        node = &nodes.find(socket.neighbor)->second;
        // A train can enter a trailing leg against the switch setting, then
        // reverse with cars still on the trunk. Follow the preceding vehicle
        // through the points without changing the player's switch setting.
        int branch = routeAt(*node->def, socket.entry, node->piece.branch);
        if (branch >= 0 && guide && guide->id == socket.neighbor && valid(*guide)) {
            const auto& guided = node->def->paths[guide->path];
            if (guided.from == socket.entry || guided.to == socket.entry) {
                branch = guide->path;
            }
        }
        int route = -1, away = 0;
        for (int i = 0; i < static_cast<int>(node->def->paths.size()); ++i) {
            if (branch >= 0 && i != branch) {
                continue;
            }
            const Path& option = node->def->paths[i];
            if (option.from == socket.entry) {
                away = 1;
            } else if (option.to == socket.entry) {
                away = -1;
            } else {
                continue;
            }
            if (!permits(option, away)) {
                continue;
            }
            route = i;
            break;
        }
        if (route < 0) {
            return false;
        }
        at = {socket.neighbor, route, away > 0 ? 0. : node->def->paths[route].length, sign * away};
        if (remaining > 1000) {
            auto [it, inserted] = visited.emplace(std::make_pair(at.id, socket.entry), traveled);
            if (!inserted) {
                remaining = std::fmod(remaining, traveled - it->second);
            }
        }
    }
    return true;
}
} // namespace play
