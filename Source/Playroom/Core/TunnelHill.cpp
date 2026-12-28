#include "Shapes.h"
#include "Rail.h"

namespace play::hillart {
constexpr unsigned turf = 0x4faa3b, bank = 0x388d38, pine = 0x126d46, leaf = 0x72bd38;
constexpr unsigned granite = 0x8c9495, stone = 0xa4aca8, dark = 0x525e61;
constexpr unsigned yellow = 0xffbf22, lemon = 0xffdf50, cream = 0xffefbe, glass = 0x234e58;

struct Hill {
    Shapes pieces;
    void box(Vec3 p, Vec3 size, unsigned tint, bool solid = false, double pitch = 0, double roll = 0) {
        pieces.push_back({p, size, tint, 0, pitch, roll, Form::Box, solid});
    }
    void oval(Vec3 p, Vec3 size, unsigned tint) {
        pieces.push_back({p, size, tint, 0, 0, 0, Form::Sphere, false});
    }
};

void tunnel(Hill& hill) {
    // A shallow crown and rounded shoulders leave a rectangular clearance
    // through the middle. Both portals share the same full-length arch lining.
    constexpr double spring = 8.85, radius = 2.6;
    hill.box({10, 0, 11.58}, {18.4, 16.8, .84}, turf, true);
    hill.box({10, 0, 11.3}, {19.1, 7.1, .45}, dark);
    for (double side : {-1., 1.}) {
        hill.box({10, side * 6.9, 5.6}, {18.1, 2.8, 11.2}, bank, true);
        hill.box({10, side * 5.16, 10.85}, {18.15, 1.75, 1.1}, bank);
        hill.box({10, side * 5.58, 9.99}, {18.2, .89, 1.7}, bank);
        hill.box({10, side * 5.72, spring / 2}, {19, .46, spring}, dark);
        for (double x : {.62, 19.38}) {
            for (int i = 0; i < 6; ++i) {
                const double course = spring / 6;
                hill.box({x, side * 6, (i + .5) * course}, {1, 1.23, course - .05}, i % 2 ? granite : stone);
            }
            hill.box({x, side * 6, .54}, {1.2, 1.6, 1.08}, granite);
            hill.box({x, side * 6, spring - .27}, {1.18, 1.45, .52}, stone);
            for (int i = 0; i < 2; ++i) {
                hill.box({x, side * (1.35 + 1.36 * i), 11.45}, {1, 1.33, .86}, i ? stone : granite);
            }
        }
        constexpr double step = pi / 8;
        for (int i = 0; i < 4; ++i) {
            const double angle = (i + .5) * step, roll = side * deg(angle);
            const double y = side * (3.4 + radius * std::sin(angle)), z = spring + radius * std::cos(angle);
            hill.box({10, y, z}, {19, 1.22, .68}, dark, false, 0, roll);
            for (double x : {.62, 19.38}) {
                hill.box({x, y, z}, {1, 1.02, .86}, i % 2 ? stone : granite, false, 0, roll);
            }
        }
    }
    for (double x : {.62, 19.38}) {
        hill.box({x, 0, 11.41}, {1.2, 1.37, 1.08}, 0xc8cdbe);
    }
}

void fir(Hill& hill, Vec3 foot, double scale) {
    hill.box(foot + Vec3{0, 0, .85} * scale, Vec3{.66, .66, 1.7} * scale, 0x905736);
    for (int i = 0; i < 3; ++i) {
        const double width = 3.2 - i * .68;
        hill.oval(foot + Vec3{0, 0, 1.93 + i * 1.08} * scale, Vec3{width, width, 2.43} * scale,
                  i == 0   ? pine
                  : i == 1 ? 0x209551
                           : 0x38ac55);
    }
}

void hut(Hill& hill, Vec3 origin) {
    // A little lineside shelter with glazed panels and a ribbed yellow roof.
    auto box = [&](Vec3 p, Vec3 size, unsigned tint) { hill.box(origin + p, size, tint); };
    box({0, 0, .22}, {4.1, 5.8, .44}, 0xb77230);
    hill.box(origin + Vec3{0, 0, 2.3}, {3.68, 5.35, 4.15}, yellow, true);
    box({0, 0, 4.8}, {1.96, 5.3, .98}, yellow);
    box({0, 0, 5.48}, {.47, 6.05, .41}, lemon);
    for (double side : {-1., 1.}) {
        box({side * 1.88, 0, 2.78}, {.13, 4.42, 1.99}, cream);
        for (double y : {-1.34, 0., 1.34}) {
            box({side * 1.96, y, 2.8}, {.11, 1.1, 1.52}, glass);
        }
        box({side * 2, 0, 1.76}, {.41, 4.63, .21}, lemon);
        box({0, side * 2.71, 1.96}, {1.97, .16, 3.51}, pine);
        box({0, side * 2.81, 2.8}, {1.47, .11, 1.27}, cream);
        box({0, side * 2.88, 2.8}, {1.13, .09, .94}, glass);
        hill.oval(origin + Vec3{.62, side * 2.86, 1.6}, {.24, .26, .24}, lemon);
        hill.box(origin + Vec3{side * 1.11, 0, 4.87}, {2.55, 6, .36}, yellow, false, -side * 29);
        for (int i = -4; i <= 4; ++i) {
            hill.box(origin + Vec3{side * 1.14, i * .69, 5.03}, {2.6, .27, .25}, lemon, false, -side * 29);
        }
    }
}
} // namespace play::hillart

namespace play {
Shapes hillShapes(const RailDef& def) {
    using namespace hillart;
    Hill hill;
    tunnel(hill);
    const auto& deck = def.paths[1];
    for (double side : {-1., 1.}) {
        // Widen the embankment beneath the elevated line as it leaves the hill.
        const auto shoulder = deck.sample(deck.length / 2 + side * 9);
        hill.box({shoulder.pos.x, side * 9, 6}, {8.8, 1.84, 12}, turf, true);
        hill.box({10, side * 8.48, 3.9}, {17.1, 1.22, 7.8}, bank, true);
        hill.box({10, side * 8.84, 1.3}, {16.3, 1.94, 2.6}, pine);
        for (double x : {2.7, 17.3}) {
            hill.oval({x, side * 7.68, 5.67}, {4.18, 3.26, 11.19}, turf);
            hill.oval({x, side * 8.62, 2.6}, {3.18, 2.45, 4.18}, bank);
            hill.oval({x, side * 7.17, 11.94}, {2.14, 1.85, 1.21}, leaf);
        }
    }
    fir(hill, {2.9, -4.4, railRise}, 1);
    fir(hill, {2.38, -1.95, railRise}, .74);
    fir(hill, {17.51, 4.94, railRise}, .82);
    hill.oval({2.39, 4.9, railRise}, {2.85, 3.06, 2.45}, bank);
    hill.oval({3.25, 3.53, railRise}, {2.24, 2.04, 1.96}, leaf);
    hut(hill, {17.11, -.89, railRise});
    return hill.pieces;
}
} // namespace play
