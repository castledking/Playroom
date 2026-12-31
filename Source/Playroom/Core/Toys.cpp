#include "Shapes.h"
#include "Rail.h"

namespace play::toyart {
constexpr unsigned coal = 0x2a3640, rubber = 0x253039, cream = 0xffedb4, brass = 0xf7ac31;
constexpr unsigned red = 0xcd3831, blue = 0x185589, teal = 0x087e72, mint = 0x52b49b;
constexpr unsigned amber = 0xffc62f, glass = 0x274959, pale = 0xffdb90, steel = 0xb5c3c4;

struct Kit {
    Shapes parts;
    void box(Vec3 p, Vec3 s, unsigned c, double yaw = 0, double pitch = 0, double roll = 0, bool solid = false) {
        parts.push_back({p, s, c, yaw, pitch, roll, Form::Box, solid});
    }
    void round(Vec3 p, Vec3 s, unsigned c, double pitch = 0, double roll = 0) {
        parts.push_back({p, s, c, 0, pitch, roll, Form::Cylinder, false});
    }
    void span(Vec3 a, Vec3 b, double width, double height, unsigned tint, double lap = 0, bool solid = false) {
        const Vec3 d = b - a;
        box((a + b) * .5, {d.length() + lap, width, height}, tint, deg(std::atan2(d.y, d.x)),
            deg(std::atan2(d.z, std::hypot(d.x, d.y))), 0, solid);
    }
};

// Rails follow the same arc-length samples as the rolling stock. Offset each
// edge *before* measuring the span so the outside rail is longer on curves.
Vec3 edge(Sample s, double width, double lift) {
    return s.pos + Vec3{-s.tangent.y, s.tangent.x, 0}.unit() * width + Vec3{0, 0, lift};
}

void roadbed(Kit& kit, const Path& path, double buffer, unsigned base, unsigned ties, unsigned rail, bool summit) {
    const auto start = kit.parts.size();
    const double length = path.length + buffer;
    const double chord = (path.sample(path.length).pos - path.sample(0).pos).length();
    const bool shaped = path.length > chord + .0001;
    auto sample = [&](double distance) {
        Sample s = path.sample(std::min(path.length, distance));
        if (distance > path.length) {
            s.pos = s.pos + s.tangent * (distance - path.length);
        }
        return s;
    };
    const int sections = shaped ? static_cast<int>(std::ceil(length / 3.)) : 1;
    Sample a = sample(0);
    for (int i = 1; i <= sections; ++i) {
        const Sample b = sample(length * i / sections);
        // A narrow overlap covers the outer corners of the curved base.
        kit.span(edge(a, 0, bedTop / 2), edge(b, 0, bedTop / 2), railWidth, bedTop, base, shaped ? .46 : 0, true);
        kit.parts.back().roadbed = true;
        for (double side : {-railGauge / 2, railGauge / 2}) {
            const double centre = railTop - railHeadHeight / 2;
            kit.span(edge(a, side, centre), edge(b, side, centre), railHeadWidth, railHeadHeight, rail, shaped ? .08 : 0);
        }
        a = b;
    }
    const int count = std::max(1, static_cast<int>(std::round(length / 3.5)));
    for (int i = 0; i < count; ++i) {
        Sample s = sample((i + .5) * length / count);
        kit.box(edge(s, 0, .82), {1.45, 7.5, .26}, ties, deg(std::atan2(s.tangent.y, s.tangent.x)),
                deg(std::atan2(s.tangent.z, std::hypot(s.tangent.x, s.tangent.y))));
    }
    for (auto i = start; i < kit.parts.size(); ++i) {
        kit.parts[i].trackProxy = true;
    }
    if (buffer >= 2) {
        const Sample end = sample(length);
        const Pose pose{end.pos, deg(std::atan2(end.tangent.y, end.tangent.x))};
        kit.box(pose.world({-1, 0, 2.6}), {1.8, 7.8, 5.2}, summit ? 0x087345 : red, pose.yaw, 0, 0, true);
        kit.box(pose.world({-2, 0, 4.2}), {.5, 7.8, .9}, summit ? 0x32ad6c : cream, pose.yaw);
        for (double y : {-railGauge / 2, railGauge / 2}) {
            kit.round(pose.world({-2, y, 2.4}), {1.55, 1.55, .8}, coal, 90);
            kit.parts.back().yaw = pose.yaw;
        }
    }
}

void guardrails(Kit& kit, const Path& path, bool ramp) {
    const Sample start = path.sample(0), middle = path.sample(path.length / 2);
    const double turn = start.tangent.x * middle.tangent.y - start.tangent.y * middle.tangent.x;
    const bool curved = std::abs(turn) > .0001;
    const int spans = curved || ramp ? static_cast<int>(std::ceil(path.length / 3.)) : 1;
    const int posts = std::max(2, static_cast<int>(std::round(path.length / (ramp ? 5.5 : 4.))));
    const unsigned fence = ramp ? 0xffcf23 : 0x2254aa;
    for (double side : {-1., 1.}) {
        // The outside of a bend is opposite its signed turn, even on a descending ramp.
        if (curved && side * turn > 0) {
            continue;
        }
        const double apron = side * (railWidth / 2 + .75);
        const double rail = side * (railWidth / 2 + 1.);
        Sample a = start;
        for (int i = 1; i <= spans; ++i) {
            const Sample b = path.sample(path.length * i / spans);
            kit.span(edge(a, apron, .34), edge(b, apron, .34), 1.7, .68, teal, curved ? .2 : 0);
            kit.parts.back().trackProxy = true;
            kit.span(edge(a, rail, 3), edge(b, rail, 3), .55, .72, fence, curved ? .08 : 0);
            kit.parts.back().trackProxy = true;
            a = b;
        }
        // Half a spacing at each socket gives one full spacing across a join.
        for (int i = 0; i < posts; ++i) {
            const Sample p = path.sample(path.length * (i + .5) / posts);
            const double yaw = deg(std::atan2(p.tangent.y, p.tangent.x));
            kit.box(edge(p, rail, 1.98), {.8, .76, 3.16}, fence, yaw);
            kit.box(edge(p, rail, 3.03), {1, .94, .63}, fence, yaw);
        }
    }
}

void viaduct(Kit& kit, double length) {
    for (double side : {-1., 1.}) {
        const double y = side * 4.6;
        kit.box({length / 2, y, .85}, {length, 1.25, 1.7}, blue, 0, 0, 0, true);
        kit.box({length / 2, y, 7.2}, {length, 1.2, 1}, amber);
        for (int i = 0; i < 3; ++i) {
            const double x = 1.5 + i * (length - 3) / 2;
            kit.box({x, y, 5.3}, {2, 1.4, 10.6}, blue, 0, 0, 0, true);
            kit.box({x, y, 10.6}, {2.3, 1.7, .7}, cream);
        }
        for (int i = 0; i < 8; ++i) {
            const double stride = (length - 3) / 8;
            kit.span({1.5 + i * stride, y, i % 2 ? 7.2 : 1.6}, {1.5 + (i + 1) * stride, y, i % 2 ? 1.6 : 7.2}, .8,
                     .95, amber, .25);
        }
    }
}

void suspensionBridge(Kit& kit, double length, unsigned tower) {
    constexpr unsigned yellow = 0xffcf23;
    const double middle = length / 2, span = middle - suspensionInset;
    auto cable = [&](Vec3 a, Vec3 b) {
        const Vec3 d = b - a;
        kit.round((a + b) * .5, {.75, .75, d.length() + .1}, yellow, deg(std::atan2(-d.x, d.z)));
    };
    for (double side : {-1., 1.}) {
        const double y = side * 5.2;
        kit.box({middle, side * 4.7, .49}, {length, 1.4, .98}, teal, 0, 0, 0, true);
        kit.round({middle, y, 1.3}, {.75, .75, length - 1.3}, yellow, 90);
        for (double dx : {-span, 0., span}) {
            const double x = middle + dx, h = dx == 0 ? 18.5 : 13.2;
            kit.box({x, y, 1.2}, {3.4, 2.4, 2.4}, tower, 0, 0, 0, true);
            kit.box({x, y, 2.6}, {2.92, 2.2, .4}, tower);
            kit.box({x, y, h / 2 + .8}, {2.45, 2, h - 2.4}, tower, 0, 0, 0, true);
            kit.box({x, y, h - .3}, {2.1, 1.75, .6}, tower);
            kit.round({x, side * 6.22, h - 1.35}, {.84, .84, .32}, yellow, 0, 90);
        }
        for (double end : {-1., 1.}) {
            // Each hanging rod meets the same parabolic cable that joins the two tower sockets.
            auto point = [&](double t) { return Vec3{middle + end * span * (1 - t), y, 11.85 + 5.3 * t * t}; };
            cable({middle + end * (middle - .7), y, 1.3}, point(0));
            constexpr int segments = 8;
            for (int i = 1; i <= segments; ++i) {
                const Vec3 p = point(double(i) / segments);
                cable(point(double(i - 1) / segments), p);
                if (i < segments) {
                    kit.round({p.x, y, (p.z + 1.3) / 2}, {.39, .39, p.z - 1.3}, yellow);
                }
            }
        }
    }
}

// Dark translucent-looking inserts in the mould, with a thin, bright face
// over each one while a train is on the span. All seven colors share batches
// across copies of the bridge, independently of their pier configuration.
void rainbowLenses(Kit& kit, double length, bool lit) {
    constexpr std::array<unsigned, 7> colors{0xff294f, 0xff831c, 0xffdf28, 0x2bff89, 0x28dcff, 0x456aff, 0xd64aff};
    const double step = (length - 3.) / colors.size();
    for (double side : {-1., 1.}) {
        for (int i = 0; i < int(colors.size()); ++i) {
            const unsigned color = lit ? colors[i] : 0x3b5e83;
            // Graduated windows up the outside of each pylon.
            kit.box({length / 2, side * (lit ? 6.19 : 6.08), 3.48 + 1.38 * i},
                    {1.82 - .105 * i, lit ? .12 : .24, 1.26}, color);
            // Side strips and the two faces of the arch remain visible from a cab.
            kit.box({1.5 + (i + .5) * step, side * (lit ? 5.58 : 5.46), .62}, {step - .19, lit ? .12 : .24, .68},
                    color);
            const double x = length / 2 + side * (lit ? .96 : .86);
            kit.box({x, (i - 3.) * 1.27, 12.95}, {lit ? .12 : .22, 1.15, .7}, color);
        }
    }
}

void rainbowBridge(Kit& kit, double length) {
    constexpr unsigned cobalt = 0x1753ac, sky = 0x2b87df, pearl = 0xfffae9, navy = 0x17385b;
    const double middle = length / 2;
    for (double side : {-1., 1.}) {
        const double y = side * 5.1;
        kit.box({middle, side * 4.7, .49}, {length, 1.4, .98}, cobalt, 0, 0, 0, true);
        kit.box({middle, y, 1.15}, {length - 1, 1.12, .34}, pearl);
        for (const double x : {suspensionInset, middle, length - suspensionInset}) {
            kit.box({x, side * 5.2, 1.2}, {3.4, 2.4, 2.4}, cobalt, 0, 0, 0, true);
            kit.box({x, side * 5.2, 2.42}, {2.88, 2.1, .35}, sky);
        }
        // White stays fan from the crown to individual sockets on each side.
        for (double sign : {-1., 1.}) {
            for (int i = 0; i < 6; ++i) {
                const double offset = 3.5 + (middle - 5.) * i / 5.;
                const Vec3 foot{middle + sign * offset, y, 1.6};
                const Vec3 tip{middle + sign * .86, y, 11.38 + i * .46};
                const Vec3 d = tip - foot;
                kit.round((foot + tip) * .5, {.36, .36, d.length() + .26}, pearl, deg(std::atan2(-d.x, d.z)));
                kit.box(foot, {1.04, 1.26, .64}, sky);
            }
        }
        kit.box({middle, y, 8.15}, {2.42, 1.92, 11.5}, pearl, 0, 0, 0, true);
        kit.box({middle, side * 6.02, 7.62}, {2.12, .18, 9.89}, navy);
        kit.box({middle, y, 13.48}, {2.44, 2.12, 1.1}, cobalt);
        kit.span({middle, y, 13.46}, {middle, 0, 17.92}, 1.82, 1.05, pearl, .15, true);
    }
    kit.box({middle, 0, 12.95}, {1.7, 9.5, 1.12}, navy, 0, 0, 0, true);
    kit.box({middle, 0, 17.89}, {2.35, 2.05, 1.2}, cobalt);
    rainbowLenses(kit, length, false);
}

void bridgePiers(Kit& kit, double x) {
    constexpr unsigned stone = 0xa8aba6, seam = 0x8c908d, cap = 0xc7c9bf;
    for (double side : {-1., 1.}) {
        const double y = side * columnOffset;
        // One tapered square pier on each side. The feet line up with the
        // stacking pads of a separate trestle one storey below.
        for (int i = 0; i < 5; ++i) {
            const double z = -railRise + i * 2.08;
            const double width = 3.55 - i * .31;
            kit.box({x, y, z + 1.04}, {width, width, 2.08}, stone, 0, 0, 0, true);
            kit.box({x, y, z + .07}, {width + .06, width + .06, .14}, seam);
        }
        kit.box({x, y, -1.28}, {2.52, 2.52, .64}, seam, 0, 0, 0, true);
        kit.box({x, side * 6.15, -.48}, {3.24, 5.5, .96}, cap, 0, 0, 0, true);
    }
}

constexpr unsigned strutBody = 0xd6d5c9, strutCollar = 0xbdbfb6, strutTop = 0xe0e0d7;

Shapes trestle(bool classic) {
    Kit kit;
    const unsigned body = classic ? teal : strutBody;
    const unsigned collar = classic ? blue : strutCollar;
    const unsigned top = classic ? amber : strutTop;
    // Only the thin saddle spans the two posts. The locomotive roof reaches
    // 10.55 cm including its rail offset, so keep the entire passage clear.
    kit.box({0, 0, railRise - .42}, {3.2, 2 * columnOffset, .84}, top, 0, 0, 0, true);
    for (double side : {-1., 1.}) {
        const double y = side * columnOffset;
        kit.box({0, y, 1.38}, {3.4, 3.4, 2.76}, body, 0, 0, 0, true);
        kit.box({0, y, .14}, {3.5, 3.5, .28}, collar);
        kit.round({0, y, 6.4}, {2.66, 2.66, 7.6}, body);
        kit.parts.back().solid = true;
        // Sloped ribs blend the square foot into the round shank.
        for (double sign : {-1., 1.}) {
            kit.box({sign * 1.28, y, 3.85}, {.48, 2.62, 2.4}, body, 0, sign * 9);
            kit.box({0, y + sign * 1.28, 3.85}, {2.62, .48, 2.4}, body, 0, 0, -sign * 9);
        }
        kit.round({0, y, 9.62}, {2.92, 2.92, 1.32}, collar);
        kit.box({0, y, railRise - .93}, {3.75, 4.2, 1.86}, top, 0, 0, 0, true);
        kit.span({0, side * 3.5, 11.48}, {0, side * 5.5, 10.57}, 3.19, .81, top);
        kit.box({0, y, railRise + .31}, {2.28, 2.28, .62}, collar);
        kit.box({0, y, railRise + .72}, {1.98, 1.98, .2}, top);
    }
    return kit.parts;
}

void station(Kit& kit, double length) {
    const double x = length / 2;
    kit.box({x, 10, 1.25}, {length, 12, 2.5}, 0xbd8250, 0, 0, 0, true);
    kit.box({x, 10, 2.5}, {length, 12, .4}, cream);
    kit.box({x, 5, 2.75}, {length, .65, .2}, brass);
    for (double shift : {-14., 14.}) {
        kit.box({x + shift, 13, 8}, {1.6, 1.6, 11}, teal, 0, 0, 0, true);
        kit.box({x + shift, 13, 3.2}, {2.3, 2.3, 2}, blue);
        kit.box({x + shift, 11, 13.1}, {1.6, 10.8, 1.4}, teal);
    }
    kit.box({x, 14, 8.5}, {9, 2, 12}, 0xeab563, 0, 0, 0, true);
    kit.box({x, 12.9, 8.8}, {6, .6, 5}, glass);
    kit.box({x, 12.5, 8.8}, {.6, .5, 5}, cream);
    kit.box({x, 12.1, 6}, {8, 2.1, .7}, red);
    for (double side : {-1., 1.}) {
        kit.box({x + side * 2.5, 11.2, 14}, {1, 1, 4}, cream);
        kit.box({x + side * 9.5, 11, 4.3}, {6, 3, 1.3}, teal);
        kit.box({x + side * 9.5, 12.2, 5.5}, {6, .7, 3.6}, teal);
        for (double dx : {-2., 2.}) {
            kit.box({x + side * 9.5 + dx, 11, 3.2}, {.7, 2.5, 1.3}, blue);
        }
        kit.box({x, 11 + side * 3.25, 14.5}, {34, 7.2, 1}, red, 0, 0, side * 21, true);
    }
    kit.box({x, 11, 15.9}, {34.5, 1.2, 1}, 0x96332d);
    kit.box({x, 5, 13}, {11, .8, 3}, blue);
    kit.round({x, 4.4, 13.5}, {5, 5, .9}, brass, 0, 90);
    kit.round({x, 3.9, 13.5}, {4, 4, .4}, cream, 0, 90);
    kit.box({x + .44, 3.6, 13.85}, {1.6, .3, .35}, coal, 0, 38);
    kit.box({x - .35, 3.6, 14.2}, {1.8, .3, .35}, coal, 0, -62);
}

// Each face reads ten past ten when approaching the raised tunnel.
void clockFace(Kit& kit, double x, double side, double z) {
    kit.round({x, side * 6.9, z}, {8.1, 8.1, .8}, 0x762b26, 0, 90);
    kit.round({x, side * 7.35, z}, {7.6, 7.6, .5}, brass, 0, 90);
    kit.round({x, side * 7.65, z}, {6.9, 6.9, .3}, cream, 0, 90);
    for (int i = 0; i < 12; ++i) {
        const double a = i * 30.;
        kit.box({x + 2.9 * std::cos(rad(a)), side * 7.85, z + 2.9 * std::sin(rad(a))},
                {i % 3 ? .44 : .8, .15, .23}, coal, 0, a);
    }
    const Vec3 hub{x, side * 8, z};
    kit.span(hub, hub + Vec3{side * 2.06, 0, 1.19}, .22, .31, coal);
    kit.span(hub, hub + Vec3{-side * 1.48, 0, 1.04}, .22, .46, coal);
    kit.round({x, side * 8.16, z}, {.87, .87, .22}, brass, 0, 90);
}

// A portal is drawn facing +Y. Only the portals are rotated, leaving the
// shared brick walls, roadbeds and clock faces in the tower's coordinate frame.
void portal(Kit& kit, Vec3 origin, double yaw, double height, unsigned trim, double jamb = 5.38) {
    const auto start = kit.parts.size();
    const double spring = height - 2.5;
    auto arch = [&](double a) { return Vec3{jamb * std::cos(a), 0, spring + 1.93 * std::sin(a)}; };
    for (int i = 0; i < 10; ++i) {
        const Vec3 a = arch(i * pi / 10), b = arch((i + 1) * pi / 10);
        const double h = height - (a.z + b.z) * .5;
        kit.box({(a.x + b.x) * .5, -1.45, height - h * .5}, {a.x - b.x, 2.7, h}, 0xb4382e);
        kit.span(a, b, .9, .84, trim, .2);
    }
    kit.box({0, 0, height - .53}, {1.48, 1.12, 1.06}, pale);
    for (double dx : {-jamb, jamb}) {
        kit.box({dx, 0, spring / 2}, {.9, .9, spring}, trim);
        kit.box({dx, 0, .86}, {1.58, 1.13, 1.72}, steel);
    }
    for (auto i = start; i < kit.parts.size(); ++i) {
        auto& part = kit.parts[i];
        part.center = origin + part.center.rotated(yaw);
        part.yaw += yaw;
    }
}

// A stone shelf and two diagonal corbels carry each outgoing track out to
// its socket. Keep the brackets either side of the track on the floor below.
void trackShelf(Kit& kit, double x, double level, double yaw) {
    const Vec3 centre{x, 0, level};
    const auto at = [&](double u, double v, double z) { return centre + Vec3{u, v, z}.rotated(yaw); };
    constexpr unsigned stone = 0xa9b6b8, shade = 0x727f84;
    const double end = towerHalfSpan;
    kit.box(at(0, end - 1.52, -.35), {13.9, 3.04, .7}, stone, yaw);
    kit.box(at(0, end - .21, -.23), {14.25, .42, .46}, 0xd2dad4, yaw);
    for (double u : {-6., 6.}) {
        kit.span(at(u, 6.86, -3.4), at(u, end - .6, -.75), 1.04, .74, shade, .24);
        kit.box(at(u, end - .87, -.96), {1.45, 1.45, .54}, stone, yaw);
    }
}

void clockTower(Kit& kit, double length) {
    const double x = length / 2;
    constexpr unsigned brick = 0xb4382e, shadow = 0x852e2a, stone = 0x888f94, jade = 0x099b76;
    // The empty ground arch accommodates the sweep of a standard curve.
    for (double side : {-1., 1.}) {
        kit.box({x, side * (archHalfWidth + 1.1), railRise / 2}, {15.4, 2.2, railRise}, brick, 0, 0, 0, true);
        kit.box({x, side * (archHalfWidth + 1.25), 1.47}, {15.6, 2.5, 1.2}, shadow);
        kit.box({x, side * (archHalfWidth + 1.4), .58}, {16, 2.8, 1.16}, stone, 0, 0, 0, true);
        kit.box({x, side * 7.74, 6.4}, {11.8, .3, 7.5}, shadow);
        kit.box({x, side * 7.92, 6.4}, {10.6, .23, 6.3}, brick);
        portal(kit, {x + side * 7.85, 0, 0}, -90 * side, railRise, 0xc6cac2, archHalfWidth + .8);
    }
    kit.box({x, 0, railRise - .37}, {16.7, 16.2, .74}, teal, 0, 0, 0, true);

    // Only the four corner piers reach the upper storey. The two middle
    // routes meet here, with clear arches in all four directions.
    for (double side : {-1., 1.}) {
        for (double dy : {-5.8, 5.8}) {
            kit.box({x + side * 6.2, dy, railRise * 1.5}, {3, 2.4, railRise}, brick, 0, 0, 0, true);
        }
        const double face = side > 0 ? 0 : 180;
        portal(kit, {x + side * 7.85, 0, railRise}, -90 * side, railRise, cream);
        portal(kit, {x, side * 7.1, railRise}, face, railRise, cream);
        trackShelf(kit, x, railRise, -90 * side);
        trackShelf(kit, x, railRise, face);
        trackShelf(kit, x, towerTop, face);
    }
    // A separate arched passage directly below the clocks carries the top
    // line along Y. The two solid side walls retain their arched windows.
    kit.box({x, 0, towerTop - .37}, {16.6, 15.4, .74}, stone, 0, 0, 0, true);
    for (double side : {-1., 1.}) {
        portal(kit, {x, side * 7.5, towerTop}, side > 0 ? 0 : 180, 12.4, cream);
        kit.box({x + side * 6.2, 0, towerTop + 6.2}, {2.8, 14.8, 12.4}, brick, 0, 0, 0, true);
        for (double y : {-6.65, 6.65}) {
            kit.box({x + side * 7.7, y, towerTop + 6.2}, {.54, 1, 12.4}, shadow);
        }
        for (double y : {-4.1, 0., 4.1}) {
            const double h = y == 0 ? 7.4 : 6.1;
            const double sill = towerTop + 1.85;
            kit.box({x + side * 7.7, y, sill + h / 2}, {.45, 3.25, h}, cream);
            kit.round({x + side * 7.7, y, sill + h}, {3.25, 3.25, .45}, cream, 90);
            kit.box({x + side * 7.95, y, sill + h / 2 + .17}, {.22, 2.5, h - .34}, glass);
            kit.round({x + side * 7.95, y, sill + h}, {2.5, 2.5, .22}, glass, 90);
            kit.box({x + side * 8.1, y, sill + h / 2 + .6}, {.16, .23, h + 1.2}, cream);
            for (double k : {.5, 1.}) {
                kit.box({x + side * 8.1, y, sill + h * k}, {.16, 2.65, .24}, cream);
            }
        }
    }

    // Cross gables give both the arch and window faces a clock.
    kit.box({x, 0, towerTop + 14.95}, {13.6, 13.6, 5.1}, brick, 0, 0, 0, true);
    kit.box({x, 0, towerTop + 12.31}, {16.4, 15.8, .62}, shadow);
    kit.box({x, 0, towerTop + 14.4}, {14.4, 14.4, .42}, shadow);
    for (double yaw : {0., 90.}) {
        const auto first = kit.parts.size();
        kit.box({x, 0, 18.5}, {10.4, 13.5, 10.4}, brick, 0, 45, 0, true);
        kit.box({x, 0, 25.7}, {1.25, 18.1, 1.1}, teal);
        for (double side : {-1., 1.}) {
            // Each slope ends at the diagonal valley of the adjoining gable.
            // The stepped tile courses leave the four clock faces unobstructed.
            for (int course = 0; course < 9; ++course) {
                const double run = course + 1.;
                const double y = side * (course + .5);
                for (double end : {-1., 1.}) {
                    kit.span({x, y, 25.8}, {x + end * run, y, 25.8 - run}, 1.01, 1.05, jade, .12);
                }
            }
            for (double end : {-1., 1.}) {
                kit.span({x, side * 8.65, 25.8}, {x + end * 9, side * 8.65, 16.8}, .88, 1.32, teal, .25);
            }
            kit.box({x, side * 7, 13.44}, {9, .6, 1.5}, blue);
            for (double dx : {-3.5, 0., 3.5}) {
                kit.round({x + dx, side * 7.35, 13.44}, {.68, .68, .28}, brass, 0, 90);
            }
            clockFace(kit, x, side, 18.85);
        }
        for (auto i = first; i < kit.parts.size(); ++i) {
            auto& part = kit.parts[i];
            part.center = Vec3{x, 0, towerTop} + (part.center - Vec3{x, 0, 0}).rotated(yaw);
            part.yaw += yaw;
        }
    }
    kit.round({x, 0, towerTop + 26.7}, {1.75, 1.75, 1.25}, brass);
    kit.round({x, 0, towerTop + 27.8}, {1.1, 1.1, 1.2}, red);
}

void chassis(Kit& kit, Chassis style) {
    const bool roundedNose = style == Chassis::SilverCab;
    const bool silver = style != Chassis::Standard;
    // Keep the running surface centred on the rails under the curved pilot.
    const double tread = silver ? .78 : 1.15;
    const double rim = silver ? 1.76 : 2.1;
    // Shorten the frame behind a rounded pilot without moving the couplers or axles.
    const double inset = roundedNose ? 2.7 : 0.;
    kit.box({-inset / 2, 0, 2.45}, {13.6 - inset, 6, 1.5}, coal, 0, 0, 0, true);
    if (roundedNose) {
        kit.round({4.1, 0, 2.45}, {6.46, 6, 1.5}, coal);
    }
    for (double sign : {-1., 1.}) {
        kit.box({sign * 7.15, 0, 1.85}, {1.7, 1.3, .65}, rubber);
        kit.round({sign * 7.8, 0, 1.85}, {1.5, 1.5, .55}, steel, 90);
        for (double x : {-4.5, 4.5}) {
            kit.round({x, sign * railGauge / 2, 1.4}, {2.8, 2.8, tread}, rubber, 0, 90);
            kit.round({x, sign * (silver ? 2.86 : 2.98), 1.4}, {rim, rim, .3}, silver ? coal : red, 0, 90);
            kit.round({x, sign * (silver ? 3.07 : 3.16), 1.4}, {.78, .78, .35}, silver ? steel : brass, 0, 90);
        }
    }
}

void locomotive(Kit& kit) {
    kit.box({0, 0, 3.2}, {14.1, 6.5, .8}, red, 0, 0, 0, true);
    kit.box({-3.9, 0, 5.8}, {5.2, 5.8, 5}, red, 0, 0, 0, true);
    kit.box({-3.9, 0, 8.45}, {6.6, 6.6, .85}, blue);
    kit.box({-3.9, 0, 8.04}, {6.4, 6.4, .32}, brass);
    kit.round({-3.9, 0, 8.88}, {2.5, 2.5, .33}, brass);
    kit.box({-1.2, 0, 6.6}, {.35, 4.9, 2}, glass);
    kit.box({-6.55, 0, 6.55}, {.28, 4.8, 2.15}, cream);
    kit.box({-6.72, 0, 6.55}, {.16, 4.35, 1.7}, glass);
    kit.box({-6.83, 0, 6.55}, {.1, .22, 1.8}, cream);
    kit.round({2.35, 0, 4.72}, {4.1, 4.1, 7.9}, red, 90);
    for (double x : {.5, 4.4}) {
        kit.round({x, 0, 4.72}, {4.24, 4.24, .45}, brass, 90);
    }
    kit.round({6.1, 0, 4.72}, {4.2, 4.2, .72}, coal, 90);
    kit.round({6.55, 0, 4.72}, {2.85, 2.85, .45}, steel, 90);
    kit.round({6.8, 0, 4.72}, {2.1, 2.1, .3}, cream, 90);
    kit.round({4.5, 0, 7}, {1.65, 1.65, 2.6}, coal);
    kit.round({4.5, 0, 8.15}, {2.45, 2.45, .65}, coal);
    kit.round({1.15, 0, 6.68}, {1.8, 1.8, 1.2}, amber);
    for (double side : {-1., 1.}) {
        kit.round({-6.6, side * 1.8, 4.4}, {.95, .95, .4}, coal, 90);
        kit.round({-6.85, side * 1.8, 4.4}, {.65, .65, .24}, amber, 90);
        kit.box({-3.9, side * 2.95, 6.6}, {3.9, .3, 2.1}, cream);
        kit.box({-3.9, side * 3.08, 6.6}, {3.3, .2, 1.7}, glass);
        kit.box({-3.9, side * 3.2, 6.6}, {.23, .2, 1.9}, cream);
        kit.box({-3.95, side * 3., 4.25}, {4.8, .35, .48}, amber);
        kit.box({0, side * 3.31, 1.55}, {9.5, .32, .44}, steel);
        kit.round({2.8, side * 2.45, 3.95}, {1.6, 1.6, 5.7}, blue, 90);
    }
}

void coach(Kit& kit) {
    kit.box({0, 0, 5}, {13.3, 5.9, 4.6}, teal, 0, 0, 0, true);
    kit.box({0, 0, 6.15}, {13.4, 6., 2.65}, cream);
    kit.box({0, 0, 7.8}, {13.9, 6.45, .9}, blue);
    kit.box({0, 0, 8.3}, {13.1, 5, .55}, blue);
    for (double side : {-1., 1.}) {
        for (int i = 0; i < 4; ++i) {
            kit.box({-4.8 + i * 3.2, side * 3., 6.1}, {2.5, .4, 1.9}, glass);
        }
        kit.box({0, side * 3., 3.85}, {13.1, .3, .5}, amber);
        kit.box({side * 6.71, 0, 5.1}, {.22, 2.6, 4.5}, blue);
        kit.box({side * 6.84, 0, 6.05}, {.14, 1.9, 1.9}, glass);
    }
}
} // namespace play::toyart

namespace play {
const Shapes& rainbowLights() {
    static const Shapes lights = [] {
        toyart::Kit kit;
        toyart::rainbowLenses(kit, longRun, true);
        return kit.parts;
    }();
    return lights;
}

// Keep wheel gauge and horizontal sockets fixed while fitting the original
// scenery to the new storey height. Re-aim pitched beams between their seats.
Shapes scaleHeight(Shapes parts, double factor) {
    for (auto& s : parts) {
        s.center.z *= factor;
        const double angle = rad(s.pitch), c = std::cos(angle), t = std::sin(angle);
        const double along = std::hypot(c, factor * t);
        s.pitch = deg(std::atan2(t * factor, c));
        s.size.x *= along;
        const double cross = std::hypot(std::cos(rad(s.roll)), factor * std::sin(rad(s.roll)));
        s.size.y *= cross;
        s.size.z *= factor / (along * cross);
        // Wheels and hubs rotate around the local Y axis. Keep a round tread.
        if (s.chassis && s.form == Form::Cylinder && std::abs(s.roll) == 90) {
            s.size.x = s.size.y;
        }
    }
    return parts;
}

Shapes withCargo(Shapes parts, Vec3 seat) {
    for (auto piece : alpineCrateShapes()) {
        piece.center = piece.center + seat;
        parts.push_back(piece);
    }
    return parts;
}

Shapes trackShapes(const std::string& key, int branch, bool raised, unsigned pierMask) {
    using namespace toyart;
    const auto entry = rails().find(key);
    if (entry == rails().end()) {
        return {};
    }
    const auto& def = entry->second;
    Kit kit;
    const bool suspension = isSuspension(key);
    const bool ramp = isIncline(key), gray = grayTrack(key);
    const bool guarded = ramp || (raised && hasRaisedVariant(key));
    for (int index = 0; index < static_cast<int>(def.paths.size()); ++index) {
        const auto& path = def.paths[index];
        const bool elevated =
            mountainStop(key) || raised || guarded || isBridge(key) || path.sample(0).pos.z >= metric::rise - .001;
        const unsigned rail = def.switchPort >= 0 ? (index == play::routeAt(def, def.switchPort, branch) ? amber
                                                     : gray ? 0x526270
                                                            : 0x885531)
                                                  : (gray       ? 0xcdd8dd
                                                     : elevated ? mint
                                                                : pale);
        if (floorRamp(key)) {
            // Short slices give the tapered lip a selectable collision shape
            // without burying pitched boxes in the floor.
            for (int i = 0; i < 10; ++i) {
                const double dx = floorRampRun / 10, x = (i + .5) * dx;
                const double h = railTop * (.04 + .96 * rampScale(x));
                kit.box({x, 0, h / 2}, {dx, railWidth, h}, gray ? 0x78848d : 0xc7894b, 0, 0, 0, true);
                kit.parts.back().trackProxy = kit.parts.back().roadbed = true;
            }
            continue;
        }
        roadbed(kit, path, path.to < 0 ? def.bufferLength : 0,
                gray       ? 0x78848d
                : elevated ? teal
                           : 0xc7894b,
                gray       ? 0x97a3aa
                : elevated ? 0x286f65
                           : 0xae6936,
                rail, mountainStop(key));
        if (guarded) {
            guardrails(kit, path, ramp);
        }
    }
    const double length = def.paths.front().length;
    const auto style = mouldKey(key);
    const auto sceneryStart = kit.parts.size();
    if (raised && isBridge(key)) {
        const auto bearings = bridgeBearings(key, length);
        for (unsigned i = 0; i < bearings.size(); ++i) {
            if (pierMask & (1u << i)) {
                bridgePiers(kit, bearings[i]);
            }
        }
    }
    const auto family = railProfile(key);
    if (family == "left" || family == "right") {
        const double side = family == "left" ? 1. : -1.;
        kit.box({halfRun, side * 4.5, .8}, {5, 3, 1.6}, blue, 0, 0, 0, true);
        kit.round({halfRun, side * 5, 2}, {2.4, 2.4, 1.2}, coal);
        kit.box({halfRun, side * 5, 2.9}, {3.5, 1, 1}, amber, branch ? -side * 45 : 0);
    } else if (family == "fork.left" || family == "fork.right" || family == "fork.y" || isThreeWay(key) ||
               family == "parallel.left" || family == "parallel.right") {
        // Orange thumb tab on a moulded shelf outside the swept wheel path.
        const bool threeWay = isThreeWay(key);
        const double side = family.ends_with("left") ? 1. : -1.;
        const double x = family == "fork.y" || threeWay ? 6. : 10.;
        const unsigned plastic = gray ? 0x78848d : raised ? teal : 0xc7894b;
        kit.box({x, side * 5.1, .33}, {5, 2.6, .66}, plastic);
        kit.box({x, side * 5.2, .71}, {threeWay ? 3.91 : 3.25, .91, .12}, coal);
        double slider = branch ? 1. : -1.;
        if (threeWay) {
            // Straight is the centre detent. Mark the throw on both sides.
            constexpr double travel = 1.35;
            slider = branch == 1 ? -travel : branch == 2 ? travel : 0.;
            for (double offset : {-travel, 0., travel}) {
                kit.box({x + offset, side * 6., .68}, {.21, .43, .09}, offset == slider ? amber : coal);
            }
        }
        kit.round({x + slider, side * 5.2, 1.29}, {.89, .89, 1.27}, 0xff760b);
    } else if (style == "bridge") {
        viaduct(kit, length);
    } else if (style == "bridge.rainbow") {
        rainbowBridge(kit, length);
    } else if (suspension) {
        suspensionBridge(kit, length, style == "bridge.red" ? red : 0x1963bb);
    } else if (key == "station") {
        station(kit, length);
    } else if (alpineCurl(key)) {
        const auto posts = alpineSupports(def);
        kit.parts.insert(kit.parts.end(), posts.begin(), posts.end());
        // The selector travels with the tongue. The capped end has a red stop.
        const bool stop = key == "alpine.end";
        kit.box({-1.9, -6.1, .43}, {5, 2.75, .86}, teal);
        kit.box({-1.9, -6.1, .91}, {3.95, 1.45, .26}, coal);
        kit.box({stop ? -3. : -.8, -6.1, 1.49}, {1.42, 1.26, 1.06}, 0xff8512);
        if (stop) {
            kit.box({.52, 0, 2.12}, {1.04, 7.94, 4.24}, red, 0, 0, 0, true);
            kit.box({1.07, 0, 3.31}, {.14, 7.08, .64}, cream);
        }
    } else if (key == "alpine.hill") {
        const auto model = scaleHeight(alpineHillShapes(), metric::verticalScale);
        kit.parts.insert(kit.parts.end(), model.begin(), model.end());
    } else if (isTower(key)) {
        clockTower(kit, length);
    } else if (key == "mountain" || tunnelHill(key) || cityLandmark(key)) {
        const auto scenery = key == "city"       ? cityCenterShapes()
                             : grandStation(key) ? grandStationShapes()
                             : key == "mountain" ? mountainShapes()
                                                 : hillShapes(def);
        kit.parts.insert(kit.parts.end(), scenery.begin(), scenery.end());
    }
    if (key.starts_with("metric.") && (isTower(key) || grandStation(key) || tunnelHill(key) || isBridge(key))) {
        auto end = kit.parts.size();
        if (isBridge(key)) {
            // Only the built-in feet sit below the deck.
            end = sceneryStart;
            while (end < kit.parts.size() && kit.parts[end].center.z < 0) {
                ++end;
            }
        }
        auto begin = kit.parts.begin() + sceneryStart;
        const auto lower = scaleHeight(Shapes(begin, kit.parts.begin() + end), metric::verticalScale);
        std::copy(lower.begin(), lower.end(), begin);
    }
    return kit.parts;
}

Shapes vehicleChassis(Chassis style) {
    toyart::Kit kit;
    toyart::chassis(kit, style);
    for (auto& piece : kit.parts) {
        piece.chassis = true;
    }
    return kit.parts;
}

Shapes vehicleShapes(bool motor) {
    toyart::Kit kit;
    kit.parts = vehicleChassis();
    if (motor) {
        toyart::locomotive(kit);
    } else {
        toyart::coach(kit);
    }
    return kit.parts;
}

Shapes mountainPlatform(bool gray) {
    using namespace toyart;
    Kit kit;
    constexpr double h = metric::plinth;
    const unsigned rim = gray ? strutBody : teal;
    const unsigned body = gray ? strutCollar : 0x145d48;
    const unsigned pad = gray ? strutTop : 0xcac6ab;
    const unsigned rib = gray ? strutBody : 0x218567;
    // A low moulded plinth with two stone pads matching the trestle feet.
    kit.box({0, 0, .43}, {8.4, 21, .86}, rim, 0, 0, 0, true);
    kit.box({0, 0, h / 2}, {7.65, 20.4, h - .8}, body, 0, 0, 0, true);
    kit.box({0, 0, h - .75}, {8.25, 20.85, .85}, rim, 0, 0, 0, true);
    for (double side : {-1., 1.}) {
        kit.box({0, side * columnOffset, h - .17}, {5.65, 5.65, .34}, pad, 0, 0, 0, true);
        for (int i = -2; i <= 2; ++i) {
            kit.box({side * 3.82, i * 3.7, h / 2}, {.48, 1.64, 3.34}, rib);
        }
    }
    return kit.parts;
}

Shapes supportShapes() {
    return toyart::trestle(true);
}

Shapes strutShapes() {
    return toyart::trestle(false);
}
} // namespace play
