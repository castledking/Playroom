#include "TrackMesh.h"

namespace play {
namespace {
struct Finish {
    unsigned base, tie, edge, rail, rack;
};
constexpr Finish honey{0xc98a49, 0xe3a965, 0xae6936, 0xffd893, 0xa36230};
constexpr Finish green{0x10664f, 0x27805a, 0x094b42, 0x5ab887, 0x0a4f3b};
constexpr Finish slate{0x78848d, 0x97a3aa, 0x4a5865, 0xcdd8dd, 0x455461};
constexpr unsigned jointInk = 0x18242a, jointLip = 0xffdb83;
constexpr double bedBevel = .115;
constexpr double tabDepth = 2.12, tabHalfWidth = .50, tabBevel = .10;
constexpr double jointGroove = .15, jointRim = .24;
// Runners and ties follow the exact spline while the connector stays flat.
// Seat them deeply enough for the 1.2 mm rise over a straight ramp's socket.
constexpr double seat = bedTop - .22;

struct Section {
    Vec3 point, right, up;
    explicit Section(Sample at)
        : point(at.pos), right(Vec3{-at.tangent.y, at.tangent.x, 0}.unit()),
          up(Vec3{-right.y * at.tangent.z, right.x * at.tangent.z, std::hypot(at.tangent.x, at.tangent.y)}) {}
};

// Sweep a chamfered moulding. The lateral vector stays horizontal on
// slopes, while the normals follow the grade. End faces are perpendicular
// to the exact socket tangent even at the ends of short curves.
struct Mould {
    TrackMesh& mesh;
    const Path& path;
    double length;
    bool ownsStart, ownsEnd;
    bool flushStart = false;
    bool tapered = false;

    // Fit even the shortest custom moulds without changing the logical port.
    double socketScale() const { return std::min(1., length * .45 / (tabDepth + jointRim)); }
    double socketDepth() const { return (tabDepth + jointRim) * socketScale(); }

    Sample sample(double d) const {
        Sample result = path.sample(d);
        if (d > path.length) {
            result.pos = result.pos + result.tangent * (d - path.length);
        }
        return result;
    }
    void strip(double from, double to, double offset, double width, double bottom, double top, double bevel,
               unsigned tint, unsigned rim = 0, bool joints = false) {
        // The bed sweep stops at the back of each socket. The mating ends
        // themselves are solid plates in the port frame, even on bends.
        const bool bed = joints && width == railWidth;
        // Every arm leaves the back of its socket in the same flat plane,
        // even when another route owns the connector at this end.
        const bool startPlate = bed && from == 0 && !flushStart;
        const bool endPlate = bed && to == length && path.to >= 0;
        if (startPlate) {
            from += socketDepth();
        }
        if (endPlate) {
            to -= socketDepth();
        }
        if (to - from < .001) {
            return;
        }
        const double l = offset - width / 2, r = offset + width / 2;
        struct Corner {
            double y, z;
        };
        const Corner profile[] = {{l, bottom},      {r, bottom},      {r, top - bevel},
                                  {r - bevel, top}, {l + bevel, top}, {l, top - bevel}};
        constexpr unsigned n = std::size(profile);
        const int segments = tapered ? std::max(1, int(std::ceil((to - from) / .55)))
                             : path.length - (path.sample(path.length).pos - path.sample(0).pos).length() > .0001
                                 ? int(std::ceil((to - from) / 1.35))
                                 : 1;
        // Shade the running rails, rack, guardrails and their vertical edges.
        const bool startJoint = joints && from == 0;
        const bool endJoint = joints && path.to >= 0 && to == length;
        auto ring = [&](double d, unsigned band = 0) {
            const double origin = startPlate && d == from ? 0. : (endPlate && d == to ? length : d);
            auto at = sample(origin);
            at.pos = at.pos + at.tangent * (d - origin);
            const Section section(at);
            auto point = [&](Corner p) { return section.point + section.right * p.y + Vec3{0, 0, p.z}; };
            const unsigned row = unsigned(mesh.vertices.size());
            for (unsigned j = 0; j < n; ++j) {
                const Corner a = profile[j], b = profile[(j + 1) % n];
                const Vec3 normal = (section.right * (b.z - a.z) - section.up * (b.y - a.y)).unit();
                const unsigned c = band ? band : (rim && (j == 1 || j == 5) ? rim : tint);
                mesh.vertices.push_back({point(a), normal, c});
                mesh.vertices.push_back({point(b), normal, c});
                if (d != from) {
                    const unsigned next = row + 2 * j, prev = next - 2 * n;
                    mesh.indices.insert(mesh.indices.end(), {prev, next, next + 1, prev, next + 1, prev + 1});
                }
            }
        };
        // Give the thin guard rail a wider collar, legible from above.
        const double scale = std::min(top > railTop ? 2. : 1., to - from);
        ring(from, startJoint ? jointInk : 0);
        if (startJoint) {
            ring(from + scale * .14, jointInk);
            ring(from + scale * .21, jointLip);
            ring(from + scale * .33);
        }
        for (int i = 1; i < segments; ++i) {
            ring(from + (to - from) * i / segments);
        }
        if (endJoint) {
            ring(to - scale * .33);
            ring(to - scale * .21, jointLip);
            ring(to - scale * .14, jointInk);
        }
        ring(to, endJoint ? jointInk : 0);
        for (int end = 0; end < 2; ++end) {
            if (end ? endPlate : startPlate) {
                continue;
            }
            const auto at = sample(end ? to : from);
            const Section section(at);
            const unsigned cap = unsigned(mesh.vertices.size());
            for (unsigned j = 0; j < n; ++j) {
                const auto p = profile[end ? n - 1 - j : j];
                mesh.vertices.push_back({section.point + section.right * p.y + Vec3{0, 0, p.z},
                                         at.tangent * (end ? 1. : -1.), rim ? rim : tint});
                if (j >= 2) {
                    mesh.indices.insert(mesh.indices.end(), {cap, cap + j - 1, cap + j});
                }
            }
        }
    }

    // Looking into a socket, one side projects and the other is cut right
    // through. Rotating this same outline 180 degrees fills the opening with
    // the other mould's own plastic. The joint never needs neighbour state.
    void connector(bool end, const Finish& f) {
        constexpr double half = railWidth / 2, edge = half - bedBevel;
        constexpr double lane = railGauge / 4 + .1;
        constexpr double low = lane - tabHalfWidth, high = lane + tabHalfWidth;
        constexpr double back = tabDepth + jointRim, shoulder = tabDepth - tabBevel;
        const auto at = sample(end ? length : 0);
        const Vec3 inward = at.tangent * (end ? -1. : 1.);
        const Vec3 right{-inward.y, inward.x, 0}, up{0, 0, 1};
        const double scale = socketScale();
        auto point = [&](double x, double y, double z = 0.) {
            return at.pos + inward * (x * scale) + right * y + up * z;
        };
        auto quad = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d, Vec3 normal, unsigned tint) {
            const unsigned i = unsigned(mesh.vertices.size());
            for (Vec3 p : {a, b, c, d}) {
                mesh.vertices.push_back({p, normal, tint});
            }
            mesh.indices.insert(mesh.indices.end(), {i, i + 1, i + 2, i, i + 2, i + 3});
        };
        // Split the two faces into bands around the slot and the clipped
        // corners. Both the top and underside leave the exact same opening.
        auto band = [&](double a, double b, double l, double r, double dl = 0, double dr = 0) {
            const Vec3 z = up * bedTop;
            const Vec3 p = point(a, l), q = point(a, r), u = point(b, r + dr), v = point(b, l + dl);
            quad(p + z, q + z, u + z, v + z, up, f.base);
            quad(v, u, q, p, up * -1, f.base);
        };
        band(-tabDepth, -shoulder, -high + tabBevel, -low - tabBevel, -tabBevel, tabBevel);
        band(-shoulder, 0, -high, -low);
        band(0, shoulder, -edge, low);
        band(0, shoulder, high, edge);
        band(shoulder, tabDepth, -edge, low, 0, tabBevel);
        band(shoulder, tabDepth, high, edge, -tabBevel);
        band(tabDepth, back, -edge, edge);

        // Trace the front wall, including the tab and the inside of the
        // recess. Never put a cap across the mouth of either feature.
        auto wall = [&](double x, double y, double u, double v) {
            const Vec3 p = point(x, y), q = point(u, v), z = up * bedTop;
            quad(p, q, q + z, p + z, (inward * (y - v) + right * ((u - x) * scale)).unit(), f.edge);
        };
        wall(0, -edge, 0, -high);
        wall(0, -low, 0, low);
        wall(0, high, 0, edge);
        for (double side : {-1., 1.}) {
            const double a = side * lane - tabHalfWidth, b = side * lane + tabHalfWidth;
            wall(0, a, side * shoulder, a);
            wall(side * shoulder, a, side * tabDepth, a + tabBevel);
            wall(side * tabDepth, a + tabBevel, side * tabDepth, b - tabBevel);
            wall(side * tabDepth, b - tabBevel, side * shoulder, b);
            wall(side * shoulder, b, 0, b);

            // Continue the outer chamfer and close the two narrow end cheeks.
            const double y = side * half, inner = side * edge;
            const Vec3 p = point(0, y), q = point(back, y);
            const Vec3 flank = right * side, z = up * (bedTop - bedBevel);
            auto cheek = [&](Vec3 a0, Vec3 a1, Vec3 a2, Vec3 a3, Vec3 n, unsigned color) {
                if (side < 0) {
                    quad(a3, a2, a1, a0, n, color);
                } else {
                    quad(a0, a1, a2, a3, n, color);
                }
            };
            cheek(point(0, inner), point(back, inner), q, p, up * -1, f.base);
            // Continue the divider down the vertical flank for strut placement
            // seen from below the track.
            auto flankBand = [&](double x, double u, unsigned face, unsigned bevel) {
                const Vec3 first = point(x, y), last = point(u, y);
                cheek(first, last, last + z, first + z, flank, face);
                cheek(first + z, last + z, point(u, inner, bedTop), point(x, inner, bedTop),
                      (up + flank).unit(), bevel);
            };
            flankBand(0, jointGroove, jointInk, jointInk);
            flankBand(jointGroove, jointRim, jointLip, jointLip);
            flankBand(jointRim, back, f.edge, f.base);
            cheek(point(0, inner), p, p + z, point(0, inner, bedTop), inward * -1, f.edge);
        }

        auto vertex = [&](double x, double y, unsigned color) {
            mesh.vertices.push_back({point(x, y, bedTop + .035), up, color});
        };
        // Sweep a dark groove and a narrow contrasting moulded lip.
        auto row = [&](double x, double y, double dx, double dy, bool begin = false) {
            const unsigned i = unsigned(mesh.vertices.size());
            vertex(x, y, jointInk);
            vertex(x + jointGroove * dx, y + jointGroove * dy, jointInk);
            vertex(x + jointRim * dx, y + jointRim * dy, jointLip);
            if (!begin) {
                for (unsigned j : {i, i + 1}) {
                    mesh.indices.insert(mesh.indices.end(), {j - 3, j, j + 1, j - 3, j + 1, j - 2});
                }
            }
        };
        constexpr double miter = .41421356237; // tan(22.5 degrees) for a 45-degree bevel
        row(0, -edge, 1, 0, true);
        row(0, -high, 1, -1);
        row(0, -low, 1, 1, true);
        row(0, low, 1, -1);
        row(tabDepth / 2, low, 0, -1);
        row(tabDepth - tabBevel, low, miter, -1);
        row(tabDepth, low + tabBevel, 1, -miter);
        row(tabDepth, high - tabBevel, 1, miter);
        row(tabDepth - tabBevel, high, miter, 1);
        row(tabDepth / 2, high, 0, 1);
        row(0, high, 1, 1);
        row(0, edge, 1, 0);
    }

    // The orange blade lies between the runners and follows the active
    // centreline. Each entrance of a T can throw its own blade independently.
    void blade(bool reverse, double lead) {
        const double base = std::max(socketDepth() + .22, lead - 2.5);
        const double tip = lead > 0 ? lead + 8.2 : 5.85;
        auto tongue = [&](double a, double b, double width) {
            strip(reverse ? length - b : a, reverse ? length - a : b, 0, width, seat, railTop - .1, .1, 0xff8016,
                  0xb54012);
        };
        tongue(base, tip - 1.8, 1.64);
        tongue(tip - 1.8, tip - .8, 1.1);
        tongue(tip - .8, tip, .62);
    }

    void deck(const Finish& f, bool elevated, int index, bool points, bool diamond, int layer, double lead,
              double middle, bool symmetric) {
        const bool second = index != 0;
        const bool fork = points && second;
        const bool through = fork && !ownsStart && !ownsEnd;
        const double begin = fork ? std::max(lead, socketDepth()) : 0.;
        const double end = length;
        // Leave the primary roadbed continuous at a crossing. Its arms overlap
        // only under the chamfer. Never raise a second pair of rail endpoints.
        auto bed = [&](double a, double b, double recess) {
            strip(a, b, 0, railWidth, recess, bedTop - recess, bedBevel, f.base, f.edge, true);
        };
        if (second && diamond) {
            bed(0, middle - railWidth / 2 + .14, 0);
            bed(middle + railWidth / 2 - .14, end, 0);
        } else if (through) {
            // Both exits on the T already have moulded ends on the curved arms.
            bed(0, end, .04);
        } else if (fork) {
            // Recess each adjoining bed by another 0.2 mm where they merge.
            // All exits are flush regardless of the number of branches.
            const double split = end - socketDepth() - 1.;
            bed(lead, split, .02 * index);
            bed(split, end, 0);
        } else {
            // The primary path already supplied the shared switch socket.
            bed(ownsStart || flushStart ? 0 : socketDepth(), path.to >= 0 && !ownsEnd ? end - socketDepth() : end,
                0);
        }

        // Mirror the tie pitch on a Y. The gap between its arms grows at
        // twice the lateral offset of either one, unlike a straight turnout.
        const double tiesFrom = fork && !symmetric ? lead : 0.;
        const int count = std::max(1, int(std::round((length - tiesFrom) / (halfRun / 4))));
        const double pitch = (length - tiesFrom) / count;
        // Move only the end ties inward to leave the rectangular tabs clear.
        constexpr double clearance = tabDepth + jointRim + .65;
        const double first = ownsStart ? clearance : 0.;
        const double last = ownsEnd ? length - clearance : length;
        for (int i = 1; first <= last && i < count; ++i) {
            const double d = std::clamp(tiesFrom + pitch * i, first, last);
            if ((diamond && std::abs(d - middle) < railWidth / 2 + .65) ||
                (through && std::abs(d - middle) > railWidth / 2) ||
                (fork && !through && std::abs(sample(d).pos.y) * (symmetric ? 2 : 1) < railWidth - .25)) {
                continue;
            }
            strip(d - .55, d + .55, 0, railWidth - .94, seat, bedTop + .155, .07, f.tie);
        }
        if (elevated && !diamond && !points) {
            // A low toothed centre strip fits between the wheels on raised toys.
            strip(0, end, 0, 1.08, seat, .99, .09, f.rack, 0, true);
            for (int i = 0; i < 2 * count; ++i) {
                const double d = (i + .5) * pitch / 2;
                strip(d - .26, d + .26, 0, .94, .94, 1.22, .07, f.tie);
            }
        }
        for (double side : {-1., 1.}) {
            const double centre = side * railGauge / 2;
            auto runner = [&](double a, double b, double z = railTop) {
                strip(a, b, centre, railHeadWidth, seat, z, .105, f.rail, f.edge, true);
            };
            if (diamond && second) {
                // Cut channels for the perpendicular running rails at the frog.
                const double gap = railHeadWidth / 2 + .035, gauge = railGauge / 2;
                runner(0, middle - gauge - gap);
                runner(middle - gauge + gap, middle + gauge - gap);
                runner(middle + gauge + gap, end);
            } else if (through) {
                runner(begin, end - socketDepth(), railTop - .085);
            } else if (points && layer) {
                const double a = std::max(lead, socketDepth());
                if (!second) {
                    strip(0, a, centre, railHeadWidth, seat, railTop, .105, 0xffb728, f.edge, true);
                }
                runner(a, end - 2, railTop - .045 * layer);
                runner(end - 2, end);
            } else {
                runner(begin, end);
            }
        }
        if (ownsStart) {
            connector(false, f);
        }
        if (ownsEnd) {
            connector(true, f);
        }
    }

    void guard(bool ramp, const Finish& finish) {
        const Vec3 a = sample(0).tangent, b = sample(length / 2).tangent;
        const double turn = a.x * b.y - a.y * b.x;
        for (double side : {-1., 1.}) {
            if (side * turn > .0001) {
                continue;
            }
            strip(0, length, side * (railWidth / 2 + .75), 1.7, 0, .68, .09, finish.base, finish.edge, true);
            strip(0, length, side * (railWidth / 2 + 1.), .55, 2.64, 3.36, .11, ramp ? 0xffcf23 : 0x2254aa, 0,
                  true);
        }
    }
};
} // namespace

TrackMesh trackMesh(const RailDef& def, bool raised, int branch) {
    TrackMesh mesh;
    const auto family = railProfile(def.key);
    const bool tee = isTee(def.key), threeWay = isThreeWay(def.key);
    // The three-way fork has a full straight down its middle. Its offshoots
    // each clear the centre roadbed like a conventional single turnout.
    const bool symmetric = tee || family == "fork.y";
    const bool split = symmetric || threeWay || family == "fork.left" || family == "fork.right" ||
                       family == "parallel.left" || family == "parallel.right";
    const bool points = split || family == "left" || family == "right";
    const bool diamond = family == "crossing" || family == "crossing.compact" || family == "city";
    const bool ramp = isIncline(def.key), gray = grayTrack(def.key);
    const bool sharedLead = !split || family == "fork.y" || threeWay;
    const double lead = railFamily(def.key) == def.key && points && sharedLead ? halfRun : 0.;
    for (int i = 0; i < int(def.paths.size()); ++i) {
        const auto& path = def.paths[i];
        const bool high = mountainStop(def.key) || raised || ramp || isBridge(def.key) ||
                          path.sample(0).pos.z >= metric::rise - .001;
        // The curved arms of a T own the sockets on both sides of the through line.
        const bool through = tee && i == 2;
        Mould mould{mesh,
                    path,
                    path.length + (path.to < 0 ? def.bufferLength : 0),
                    !through && def.key != "alpine.end" && (i == 0 || path.from != def.switchPort),
                    !through && path.to >= 0 && (i == 0 || path.to != def.switchPort),
                    def.key == "alpine.end",
                    floorRamp(def.key)};
        const bool selected = i == (tee ? routeAt(def, def.switchPort, branch) : branch);
        Finish finish = gray ? slate : high ? green : honey;
        if (def.switchPort >= 0) {
            // Also highlight custom turnouts, whose shared port can be at either end.
            finish.rail = selected ? 0xffb728 : gray ? 0x526270 : 0x936035;
        }
        const double middle = family == "city" && i == 0 ? cityCrossingX : mould.length / 2;
        // Keep the selected runners on top and separate the two idle pairs
        // where they cross each other. Only the straight owns the shared lead.
        const int layer = threeWay ? (i + 3 - branch) % 3 : (selected ? 0 : 1);
        // Only the tower's middle pair intersect. Its upper rail has a continuous bed and rack.
        const bool crossing = diamond || (isTower(family) && i < 2);
        mould.deck(finish, high, i, points, crossing, layer, lead, middle, symmetric);
        if (split && routeAt(def, path.from, branch) == i) {
            mould.blade(false, lead);
        }
        if (tee && routeAt(def, path.to, branch) == i) {
            mould.blade(true, lead);
        }
        if (ramp || (raised && hasRaisedVariant(def.key))) {
            mould.guard(ramp, finish);
        }
    }
    if (floorRamp(def.key)) {
        // Leave a 0.6 mm lip so the end faces stay closed. Transform normals
        // with the same taper as the bed, runners and transverse ribs.
        for (auto& v : mesh.vertices) {
            const double scale = .04 + .96 * rampScale(v.position.x);
            const double grade = .96 * v.position.z * rampSlope(v.position.x);
            v.normal = Vec3{scale * v.normal.x - grade * v.normal.z, scale * v.normal.y, v.normal.z}.unit();
            v.position.z *= scale;
        }
    }
    return mesh;
}
} // namespace play
