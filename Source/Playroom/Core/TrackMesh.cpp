#include "TrackMesh.h"

namespace play {
namespace {
struct Finish {
    unsigned base, tie, edge, rail, rack;
};
constexpr Finish honey{0xc98a49, 0xe3a965, 0xae6936, 0xffd893, 0xa36230};
constexpr Finish green{0x10664f, 0x27805a, 0x094b42, 0x5ab887, 0x0a4f3b};
constexpr unsigned jointInk = 0x18242a, jointLip = 0xffdb83;
constexpr double bedBevel = .115;
constexpr double tabDepth = 2.12, tabHalfWidth = .50, tabBevel = .10;
constexpr double jointGroove = .15, jointRim = .24;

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

    Sample sample(double d) const {
        Sample result = path.sample(d);
        if (d > path.length) {
            result.pos = result.pos + result.tangent * (d - path.length);
        }
        return result;
    }
    void strip(double from, double to, double offset, double width, double bottom, double top, double bevel,
               unsigned tint, unsigned rim = 0, bool joints = false) {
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
        const int segments = path.length - (path.sample(path.length).pos - path.sample(0).pos).length() > .0001
                                 ? int(std::ceil((to - from) / 1.35))
                                 : 1;
        // Shade the existing sweep at the socket, including the vertical
        // edges. Keep the deck face free for the interlocking outline below.
        const bool startJoint = joints && from == 0;
        const bool endJoint = joints && path.to >= 0 && to == length;
        auto ring = [&](double d, unsigned band = 0) {
            const auto at = sample(d);
            const Section section(at);
            auto point = [&](Corner p) { return section.point + section.right * p.y + Vec3{0, 0, p.z}; };
            const unsigned row = unsigned(mesh.vertices.size());
            for (unsigned j = 0; j < n; ++j) {
                const Corner a = profile[j], b = profile[(j + 1) % n];
                const Vec3 normal = (section.right * (b.z - a.z) - section.up * (b.y - a.y)).unit();
                const bool deckFace = j == 3 && width == railWidth;
                const unsigned c = band && !deckFace ? band : (rim && (j == 1 || j == 5) ? rim : tint);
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

    // Each socket owns a tab on its right and an opening on its left.
    // Turning either piece through 180 degrees mates the outlines. All
    // vertices stay on this side of the socket, even on curves and ramps.
    void connector(bool end) {
        constexpr double edge = railWidth / 2 - bedBevel;
        constexpr double lane = railGauge / 4 + .1;
        const double depth = std::min(1., length / (2 * (tabDepth + jointRim) + .1));
        auto vertex = [&](double x, double y, unsigned color) {
            const Section s(sample(end ? length - depth * x : depth * x));
            const Vec3 point = s.point + s.right * (end ? -y : y) + Vec3{0, 0, bedTop + .035};
            mesh.vertices.push_back({point, s.up, color});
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
        // Two broad, opposing rectangular tongues fit between the running
        // rails and the centre rack. Clip only the outer corners of the mould.
        constexpr double low = lane - tabHalfWidth, high = lane + tabHalfWidth;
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

    void deck(const Finish& f, bool elevated, bool second, bool points, bool diamond, bool selected, double lead) {
        const double middle = length / 2;
        const bool fork = points && second;
        const double begin = fork ? lead : 0.;
        const double end = length;
        // Leave the primary roadbed continuous at a crossing. Its arms overlap
        // only under the chamfer. Never raise a second pair of rail endpoints.
        auto bed = [&](double a, double b, double recess) {
            strip(a, b, 0, railWidth, recess, bedTop - recess, bedBevel, f.base, f.edge, true);
        };
        if (second && diamond) {
            bed(0, middle - railWidth / 2 + .14, 0);
            bed(middle + railWidth / 2 - .14, end, 0);
        } else if (fork) {
            // The concealed portion of the branch is recessed 0.2 mm so the
            // moulds can't flicker where they merge. Both exits are flush.
            bed(begin, end - 2, .02);
            bed(end - 2, end, 0);
        } else {
            bed(0, end, 0);
        }

        const double tiesFrom = fork ? lead : 0.;
        const int count = std::max(1, int(std::round((length - tiesFrom) / (halfRun / 4))));
        const double pitch = (length - tiesFrom) / count;
        // Move only the end ties inward to leave the rectangular tabs clear.
        constexpr double clearance = tabDepth + jointRim + .65;
        const double first = ownsStart ? clearance : 0.;
        const double last = ownsEnd ? length - clearance : length;
        for (int i = 1; first <= last && i < count; ++i) {
            const double d = std::clamp(tiesFrom + pitch * i, first, last);
            if ((diamond && std::abs(d - middle) < railWidth / 2 + .65) ||
                (fork && std::abs(sample(d).pos.y) < railWidth - .25)) {
                continue;
            }
            strip(d - .55, d + .55, 0, railWidth - .94, bedTop - .045, bedTop + .155, .07, f.tie);
        }
        if (elevated && !diamond && !points) {
            // A low toothed centre strip fits between the wheels on raised toys.
            strip(0, end, 0, 1.08, bedTop - .06, .99, .09, f.rack, 0, true);
            for (int i = 0; i < 2 * count; ++i) {
                const double d = (i + .5) * pitch / 2;
                strip(d - .26, d + .26, 0, .94, .94, 1.22, .07, f.tie);
            }
        }
        for (double side : {-1., 1.}) {
            const double centre = side * railGauge / 2;
            auto runner = [&](double a, double b, double z = railTop) {
                strip(a, b, centre, railHeadWidth, bedTop - .06, z, .105, f.rail, f.edge, true);
            };
            if (diamond && second) {
                // Cut channels for the perpendicular running rails at the frog.
                const double gap = railHeadWidth / 2 + .035, gauge = railGauge / 2;
                runner(0, middle - gauge - gap);
                runner(middle - gauge + gap, middle + gauge - gap);
                runner(middle + gauge + gap, end);
            } else if (points && !selected) {
                const double a = second ? std::max(begin, .5) : lead;
                if (!second) {
                    strip(0, a, centre, railHeadWidth, bedTop - .06, railTop, .105, 0xffb728, f.edge, true);
                }
                runner(a, end - 2, railTop - .045);
                runner(end - 2, end);
            } else {
                runner(begin, end);
            }
        }
        if (ownsStart) {
            connector(false);
        }
        if (ownsEnd) {
            connector(true);
        }
    }

    void guard(bool ramp) {
        const Vec3 a = sample(0).tangent, b = sample(length / 2).tangent;
        const double turn = a.x * b.y - a.y * b.x;
        for (double side : {-1., 1.}) {
            if (side * turn > .0001) {
                continue;
            }
            strip(0, length, side * (railWidth / 2 + .75), 1.7, 0, .68, .09, green.base, green.edge, true);
            strip(0, length, side * (railWidth / 2 + 1.), .55, 2.64, 3.36, .11, ramp ? 0xffcf23 : 0x2254aa, 0,
                  true);
        }
    }
};
} // namespace

TrackMesh trackMesh(const RailDef& def, bool raised, int branch) {
    TrackMesh mesh;
    const auto family = railFamily(def.key);
    const bool points = family == "left" || family == "right";
    const bool diamond = family == "crossing" || family == "crossing.compact" || family == "tower";
    const bool ramp = isIncline(def.key);
    for (int i = 0; i < int(def.paths.size()); ++i) {
        const auto& path = def.paths[i];
        const bool high = raised || ramp || isBridge(def.key) || path.sample(0).pos.z >= railRise;
        // Only the first route owns the shared end of a turnout.
        Mould mould{mesh, path, path.length + (path.to < 0 ? def.bufferLength : 0),
                    i == 0 || path.from != def.switchPort, path.to >= 0 && (i == 0 || path.to != def.switchPort)};
        Finish finish = high ? green : honey;
        if (def.switchPort >= 0) {
            // Also highlight custom turnouts, whose shared port can be at either end.
            finish.rail = branch == i ? 0xffb728 : 0x936035;
        }
        mould.deck(finish, high, i != 0, points, diamond, branch == i, family == def.key ? halfRun : 0.);
        if (ramp || (raised && hasRaisedVariant(def.key))) {
            mould.guard(ramp);
        }
    }
    return mesh;
}
} // namespace play
