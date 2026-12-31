#include "Shapes.h"
#include "Rail.h"

namespace play::mountainart {
constexpr double summit = railRise * 3;
constexpr unsigned spruce = 0x145849, moss = 0x20735b, shade = 0x114737;
constexpr unsigned shale = 0x788d8a, frost = 0xb2c6c5, snow = 0xf4faf0;
constexpr unsigned timber = 0x774126, plaster = 0xffe4a6, tile = 0xcc632b, pane = 0x277089;
constexpr unsigned amber = 0xffbb20, yellow = 0xffd329, scarlet = 0xd93724, soot = 0x27313b;

struct Model {
    Shapes parts;

    void box(Vec3 p, Vec3 size, unsigned color, bool solid = false, double yaw = 0, double pitch = 0,
             double roll = 0) {
        parts.push_back({p, size, color, yaw, pitch, roll, Form::Box, solid});
    }
    void rock(Vec3 p, Vec3 size, unsigned color, bool solid = false) {
        parts.push_back({p, size, color, 0, 0, 0, Form::Sphere, solid});
    }
    void drum(Vec3 p, Vec3 size, unsigned color, bool solid = false, double pitch = 0, double roll = 0) {
        parts.push_back({p, size, color, 0, pitch, roll, Form::Cylinder, solid});
    }
    void beam(Vec3 a, Vec3 b, double breadth, double thickness, unsigned color, bool solid = false) {
        const Vec3 d = b - a;
        box((a + b) * .5, {d.length(), breadth, thickness}, color, solid, 0, deg(std::atan2(d.z, d.x)));
    }
};

void fir(Model& m, Vec3 foot, double height, bool alpine) {
    auto at = [&](double fraction) { return foot + Vec3{0, 0, fraction * height}; };
    m.drum(at(.44), {height * .14, height * .14, height * .88}, timber);
    // Broad molded skirts with shadowed rims and a smaller snow cap on each tier.
    for (int i = 0; i < 4; ++i) {
        const double z = .24 + i * .18, d = height * (.56 - .105 * i);
        m.drum(at(z), {d, d, height * .065}, shade);
        m.rock(at(z + .046), {d, d, height * .245}, alpine ? 0x298354 : 0x24833c);
        if (alpine) {
            m.rock(at(z + .118), {d * .86, d * .86, height * .12}, snow);
        }
    }
    m.rock(at(.933), {height * .135, height * .135, height * .134}, alpine ? snow : 0x24833c);
}

void hillside(Model& m) {
    // The cliff narrows around the cargo opening, then rounds over below the
    // rail. Each course recedes from the approaching slope on the left.
    m.drum({20, 8, 4.75}, {27, 23, 9.5}, shade, true);
    m.drum({20, 5, 11.75}, {27, 29, 4.5}, shade, true);
    m.drum({20.5, 6, 18}, {26, 27, 18}, spruce, true);
    m.drum({21, 6, 27.6}, {24.6, 24, 10.8}, spruce, true);
    m.rock({22.8, 6, 31.4}, {21, 24, 6.6}, moss, true);
    m.drum({24, 5, summit - 2.3}, {15.6, 21, 4.6}, spruce, true);
    m.rock({23.5, -.8, 32.65}, {18.4, 12, 5.8}, spruce, true);

    // Break up the vertical faces with shorter, staggered facets. The two
    // cheeks of the chute stop either side of the opening at ground level.
    auto ridge = [&](double x, double y, double top, double yaw, unsigned color, double foot = 0.) {
        const double h = top - foot;
        m.box({x, y, foot + h * .32}, {6.2, 6, h * .64}, color, true, yaw);
        m.box({x, y, foot + h * .71}, {5.9, 5.6, h * .42}, color, true, yaw + 13);
        m.box({x, y, foot + h * .52}, {4.3, 6.3, h * .44}, moss, false, yaw + 12, -14);
        m.rock({x, y, foot + h * .87}, {7, 6.8, h * .26}, color);
    };
    ridge(7.4, -1, 20, 17, moss);
    ridge(10.5, -5, 15, -14, spruce);
    ridge(13.2, -5.7, 27, 25, shade);
    ridge(20.5, -4.7, 34, -20, spruce, 9.5);
    ridge(28, -5.5, 24, 33, moss);
    ridge(30, -3, 31, 12, spruce);
    ridge(30.8, 4, 27, -12, shade);
    ridge(30.5, 11.5, 32, 17, spruce);
    ridge(26.2, 16.2, 34, -25, moss);
    ridge(18.5, 16, 32, 14, shade);
    ridge(10, 15.6, 30, -16, spruce);
    ridge(7, 8, 26, 27, moss);

    // The rounded lip and recessed amber slider sit directly above the tray.
    m.rock({20.5, -5.1, 26.7}, {16.4, 9.4, 12.1}, spruce, true);
    m.rock({20.5, -6.5, 28.7}, {13.8, 7.8, 6.9}, moss);
    m.box({20.5, -10.31, 28.6}, {3.6, .27, 1.6}, shade);
    m.box({20.5, -10.53, 28.5}, {2.4, .5, .82}, amber);
    m.rock({20.5, -5.4, 12.3}, {14.5, 10, 5.6}, moss);
    m.rock({6, -5.6, 4.5}, {11.6, 12, 5}, moss);
    m.drum({6, -5.6, 2.3}, {11.6, 12, 4.6}, spruce, true);
    fir(m, {4.1, -6.4, 5.5}, 9, false);
    fir(m, {8.2, -8.2, 5.3}, 7.6, false);
    m.rock({8.1, -.5, 21.7}, {9.6, 9.4, 6.2}, spruce, true);
    for (double dx : {-1.5, 0., 1.5}) {
        m.rock({7 + dx, -2.8, 24}, {2.6, 3, 3.9 - std::abs(dx)}, 0x399446);
    }

    // Keep the snow bank behind the swept path of the curved approach.
    m.rock({11.5, 13.5, 31.5}, {15, 11.7, 8.8}, spruce, true);
    m.rock({11.2, 13.2, 35.6}, {13.4, 11, 9.2}, shale, true);
    m.rock({10.6, 13, 38.7}, {11.8, 10.6, 7}, frost, true);
    m.rock({10.6, 13, 40.3}, {11.9, 10.7, 4.3}, snow);
    for (double y : {10.5, 13.5, 16.4}) {
        m.rock({6.5, y, 37.2}, {4.1, 5.4, 5.5}, shale);
        m.rock({6.5, y, 39.3}, {4.2, 5.5, 2.1}, snow);
    }
    fir(m, {11.7, 11, 41.3}, 10.8, true);
    fir(m, {9, 15.6, 40.7}, 8.6, true);
}

void lodge(Model& m) {
    constexpr double x = 24, y = 12.5;
    constexpr double sill = summit + .3, eave = sill + 12, peak = eave + 6.3;
    m.box({x, y + .5, sill - .65}, {17.5, 14.5, 1.3}, shale, true);
    // Leave a full crate-width loading bay on the track-facing side.
    constexpr double hatch = x - 2.4;
    m.box({x, y, sill + 9}, {12, 10.6, 6}, plaster, true);
    m.box({x, y + 2.5, sill + 3}, {12, 5.6, 6}, plaster, true);
    m.box({x - 5.7, y - 2.8, sill + 3}, {.6, 5, 6}, plaster, true);
    m.box({x + 3.3, y - 2.8, sill + 3}, {5.4, 5, 6}, plaster, true);
    m.box({hatch, y - .36, sill + 3.3}, {6, .16, 5.4}, soot);
    m.box({hatch, y - 2.8, sill + .92}, {6, 5.2, .18}, soot);
    m.box({hatch, y - 5.58, sill + .8}, {6.4, .6, .52}, amber);
    m.box({hatch + 3.2, y - 5.4, sill + 3}, {.5, .48, 6}, timber);
    m.box({x, y, eave}, {8.4, 10.5, 8.4}, plaster, true, 0, 45);
    for (double z : {sill + .5, sill + 6, eave}) {
        m.box({x, y, z}, {12.6, 11, .73}, timber);
    }
    for (double side : {-1., 1.}) {
        const double face = y + side * 5.4;
        for (double dx : {-5.8, 0., 5.8}) {
            const double height = side < 0 && dx == 0 ? 6 : 12;
            m.box({x + dx, face, eave - height / 2}, {.5, .48, height}, timber);
        }
        // Two storeys of painted sash windows and an inset timber door facing the rails.
        for (double z : {sill + 3.2, sill + 9}) {
            for (double dx : {-2.85, 2.85}) {
                if (side < 0 && z < sill + 6) {
                    continue;
                }
                m.box({x + dx, face, z}, {3.95, .4, 3.5}, timber);
                m.box({x + dx, face + side * .25, z}, {3.3, .2, 2.82}, pane);
                m.box({x + dx, face + side * .36, z}, {.2, .14, 2.85}, plaster);
            }
            m.box({x + side * 6.1, y, z}, {.36, 5.1, 3.55}, timber);
            m.box({x + side * 6.3, y, z}, {.16, 4.4, 2.86}, pane);
            m.box({x + side * 6.4, y, z}, {.1, .22, 2.9}, plaster);
        }
        m.box({x, face, eave + 2.9}, {.38, .35, 5.8}, timber);
        m.box({x, face, eave + 2.7}, {6.3, .35, .4}, timber);
        for (double dx : {-3., 3.}) {
            m.beam({x, face, eave}, {x + dx, face, eave + 3}, .38, .4, timber);
        }
        const Vec3 ridge{x, y, peak}, verge{x + side * 7, y, peak - 7};
        m.beam(ridge, verge, 12.65, .98, tile, true);
        for (double dy : {-6.36, 6.36}) {
            m.beam(ridge + Vec3{0, dy, 0}, verge + Vec3{0, dy, 0}, .28, .85, timber);
        }
    }
    m.box({x + 3.3, y - 5.45, sill + 2.49}, {3.35, .5, 4.98}, timber);
    m.box({x + 3.3, y - 5.75, sill + 3.55}, {2.4, .17, 1.9}, pane);
    m.rock({x + 4.35, y - 5.81, sill + 1.95}, {.52, .52, .52}, 0xffbd42);
    m.box({x, y, peak}, {1, 13.1, .9}, tile);
    m.box({x + 3.5, y + 2.5, peak - 1.84}, {1.95, 2.1, 5.4}, 0xb7442c);
    m.box({x + 3.5, y + 2.5, peak + .85}, {2.42, 2.57, .65}, 0x8d3224);
}

constexpr double alpineTop = 2 * railRise;

void cliff(Model& m, double x, double y, double height, double width, double yaw, unsigned tint) {
    // Each moulded rock rib steps back from its broad foot in two facets.
    m.box({x, y, height * .31}, {width, width, height * .62}, tint, true, yaw);
    m.box({x, y, height * .73}, {width * .86, width * .86, height * .41}, tint, true, yaw + 12);
    m.box({x, y, height * .76}, {width * .7, width * .8, height * .38}, tint, false, yaw - 17, -12);
    m.rock({x, y, height * .9}, {width, width, height * .2}, tint);
}

void cargoChute(Model& m) {
    constexpr double x = 20.5;
    // Recess the black mouth into the cliff so the crate can actually sit in the tray.
    m.box({x, -3.6, 4.5}, {9, .5, 7.5}, 0x162626, true);
    m.box({x, -6, 8.6}, {10, 5.2, 1.65}, shade, true);
    m.box({x, -7.5, .5}, {8.5, 8.7, 1}, shale, true);
    m.box({x, -11.4, 1.41}, {8.5, .83, .82}, frost, true);
    for (double side : {-1., 1.}) {
        m.box({x + side * 3.85, -6.8, 4.5}, {1.3, 6.1, 7.3}, shade, true);
        m.box({x + side * 3.65, -8.82, 1.8}, {1.02, 5.96, 1.6}, frost, true);
        for (int i = 0; i < 3; ++i) {
            m.box({x + side * 3.65, -10.78 + i * 1.9, 2.78}, {1.06, 1.12, .45}, frost);
        }
        m.box({x + side * 1.28, -8.69, 8.85}, {3.37, .35, .64}, amber, false, 0, 30 * side);
    }
}

void chalet(Model& m) {
    constexpr double x = 20.5, y = 13, sill = alpineTop + 2, eave = sill + 11.6, peak = eave + 6.9;
    // A cargo hatch directly across from the wagon when it rests against the buffer.
    m.box({x, y, alpineTop + .25}, {14.6, 14.9, 1.15}, shale, true);
    m.box({x, y, sill - .6}, {13.6, 13.7, 1.2}, plaster, true);
    m.box({x, y + 2.7, sill + 2.6}, {13, 7.3, 5.2}, plaster, true);
    m.box({x, y - 1.04, sill + 2.5}, {6.5, .17, 5}, soot);
    m.box({x, 8.5, sill - .06}, {5.9, 4.7, .16}, soot);
    m.box({x, 5.92, sill - .32}, {6.4, .56, .64}, amber);
    m.box({x, y, sill + 8.4}, {13, 12.7, 6.4}, plaster, true);
    m.box({x, y, eave}, {9.1, 12.7, 9.1}, plaster, true, 0, 45);
    m.box({x, y, peak}, {1, 15.6, .94}, 0xab361e);
    m.box({x, y + 6.46, sill + 2.36}, {3.87, .48, 5.52}, timber);
    m.box({x, y + 6.78, sill + 3.47}, {2.92, .26, 2.34}, pane);
    m.rock({x - 1.46, y + 6.86, sill + 1.76}, {.52, .43, .52}, amber);
    for (double side : {-1., 1.}) {
        m.box({x + side * 4.97, 9.31, sill + 2.6}, {3.06, 5.4, 5.2}, plaster, true);
        m.box({x + side * 3.37, 9.26, sill + 2.63}, {.54, 6.31, 5.26}, timber);
        m.box({x + side * 6.44, y, sill + 8.3}, {.52, 13.4, 6.6}, timber);
        m.box({x + side * 6.58, y, sill + 8.27}, {.31, 7, 3.92}, timber);
        for (int i = -1; i <= 1; ++i) {
            m.box({x + side * 6.78, y + i * 2.13, sill + 8.27}, {.2, 1.83, 3.14}, pane);
        }
        const double face = y + side * 6.47;
        m.box({x, face, sill + 8.3}, {10.8, .48, 4.5}, timber);
        for (int i = -2; i <= 2; ++i) {
            m.box({x + i * 2, face + side * .27, sill + 8.3}, {1.7, .2, 3.72}, pane);
        }
        m.box({x, face + side * .4, sill + 5.99}, {11.6, 1.2, .52}, tile);
        m.box({x, face, eave + 3.06}, {.56, .53, 6.12}, timber);
        for (double dx : {-1., 1.}) {
            m.beam({x + dx * 5.8, face, eave}, {x, face, eave + 3.7}, .48, .51, timber);
        }
        m.beam({x, y, peak}, {x + side * 7.87, y, peak - 7.87}, 15.5, .94, tile, true);
        for (int i = -5; i <= 5; ++i) {
            m.box({x + side * 4.2, y + i * 1.39, peak - 3.43}, {10.95, .23, .35}, 0xde5827, false, 0, -side * 45);
        }
    }
    for (double z : {sill + 5.19, eave}) {
        m.box({x, y, z}, {14.1, 13.65, .58}, timber);
    }
    m.box({x + 3.8, y + 2.86, peak - 1.98}, {2.32, 2.5, 6.1}, 0xb53f24);
    m.box({x + 3.8, y + 2.86, peak + 1.22}, {2.73, 2.92, .54}, 0x913421);
}
} // namespace play::mountainart

namespace play {
Shapes mountainShapes() {
    using namespace mountainart;
    Model m;
    hillside(m);
    cargoChute(m);
    lodge(m);
    return m.parts;
}

Shapes alpineLodgeShapes() {
    using namespace mountainart;
    Model m;
    m.box({19, 7.5, (alpineTop - .11) / 2}, {26, 21.7, alpineTop - .11}, spruce, true);
    m.box({20, -5.9, alpineTop - 7.6}, {20, 6, 14}, spruce, true);
    m.box({16.2, 0, alpineTop - .62}, {31.6, 9.6, 1.24}, shade, true);
    m.beam({1, 0, alpineTop - 1.65}, {9, 0, alpineTop - 8.1}, 7.8, 2.1, moss, true);
    cliff(m, 6, -3.4, 19, 6.4, 17, moss);
    cliff(m, 9.3, -7.2, 14, 6.1, 24, spruce);
    cliff(m, 13.5, -8.2, 21, 5.1, 20, moss);
    cliff(m, 27.6, -7.6, 18, 5.4, 13, shade);
    cliff(m, 31.1, -5.6, 15, 6, -14, moss);
    cliff(m, 31.4, 1.5, 23.2, 6.2, 18, spruce);
    cliff(m, 31.1, 10.9, 25.5, 6.6, 12, moss);
    cliff(m, 29.4, 17.5, 23, 6, -17, spruce);
    cliff(m, 11.1, 17.3, 24, 6.2, 19, moss);
    cliff(m, 5.8, 13.9, 18.9, 7.8, -13, spruce);
    cliff(m, 6.15, 6.2, 20.9, 6.2, 16, moss);
    for (double side : {-1., 1.}) {
        m.box({20.5 + side * 3.32, -8.63, 15.9}, {6.8, 3, 8.82}, moss, false, 0, -side * 22);
        m.box({20.5 + side * 2.2, -8.62, 18.7}, {4.8, 2.96, 6.32}, spruce, false, 0, side * 26);
        m.box({20.5 + side * 4.78, 17.8, 11.85}, {7.9, 3.67, 19.95}, moss, false, side * 7, side * 8);
    }
    m.rock({20.5, -8.9, 10.45}, {8.3, 3.58, 2.9}, spruce);
    cargoChute(m);
    chalet(m);
    for (double x : {8.8, 30.6}) {
        m.rock({x, 12.9, alpineTop - 1.6}, {10.6, 15.3, 9}, frost, true);
        m.rock({x, 12.9, alpineTop + .44}, {10.2, 14.4, 5.91}, snow);
        for (double y : {8.38, 12.62, 16.81}) {
            const double dx = x < 20 ? -3.26 : 3.26;
            m.rock({x + dx, y, alpineTop - 2.24}, {3.84, 5.12, 7.4}, shale);
            m.rock({x + dx, y, alpineTop + .34}, {3.92, 5.2, 3.71}, snow);
        }
    }
    fir(m, {8.6, 10.5, alpineTop + 2.75}, 9.4, true);
    fir(m, {6.8, 15.3, alpineTop + 2.05}, 7.1, true);
    fir(m, {31.4, 13.9, alpineTop + 2.8}, 11, true);
    return m.parts;
}

Shapes alpineHillShapes() {
    using namespace mountainart;
    Model m;
    // The railway below passes along X. Keep the bridge deck flush with
    // the adjoining curl and both snow banks clear of the upper line.
    m.box({10, 0, railRise - .45}, {18.8, 17.2, .9}, spruce, true);
    m.box({10, 0, railRise - .97}, {18.8, 7.4, .25}, shade);
    // Extend the saddle to meet the high socket of the spiral. Its two
    // stepped shoulders taper down behind the arch, away from the track below.
    constexpr double reach = metric::jumboRadius - 10;
    m.box({10, -10 - reach / 2, railRise - .6}, {9.55, reach, 1.2}, moss, true);
    m.box({10, -10 - .32 * reach, 5.4}, {8, .64 * reach, 10.8}, spruce, true);
    m.box({10, -10 - .82 * reach, 9.4}, {7.5, .36 * reach, 2.8}, spruce, true);
    for (double side : {-1., 1.}) {
        cliff(m, 10 + side * 3.84, -12.26, 11, 3.6, 10, moss);
        cliff(m, 10 + side * 2.23, -17.15, 9.39, 4.3, 18, shade);
    }
    for (double side : {-1., 1.}) {
        m.box({10, side * 7.35, (railRise - .09) / 2}, {18.8, 3.8, railRise - .09}, spruce, true);
        m.box({10, side * 9.48, railRise / 2}, {9.5, 1.04, railRise}, moss, true);
        m.box({10, side * 5.37, 4.55}, {18.78, .29, 9.1}, shade);
        for (double x : {2.25, 17.75}) {
            cliff(m, x, side * 7.6, railRise + .29, 3.45, side * 12, moss);
            m.rock({x, side * 5.1, railRise - .92}, {4.27, 9, 3.8}, frost);
            m.rock({x, side * 4.2, railRise + .32}, {4.26, 10.9, 1.8}, snow);
            m.rock({x, side * 7.11, railRise - .21}, {4.3, 4.7, 3.28}, snow);
        }
        // A continuous curved soffit and two pale, rounded moulded fascias.
        constexpr double radius = 2.5, spring = railRise - radius - .5;
        for (double x : {.68, 19.32}) {
            m.box({x, side * 5.84, spring / 2}, {1.22, 1.24, spring}, shale);
            m.box({x, side * 5.91, .57}, {1.32, 1.46, 1.14}, frost);
            m.box({x, side * 1.7, railRise - .52}, {1.23, 3.4, 1.02}, frost);
        }
        constexpr double step = pi / 10;
        for (int i = 0; i < 5; ++i) {
            const double a = step * (i + .5);
            const double y = side * (3.35 + radius * std::sin(a)), z = spring + radius * std::cos(a);
            m.box({10, y, z}, {19, .89, 1.18}, shade, false, 0, 0, side * deg(a));
            for (double x : {.68, 19.32}) {
                m.box({x, y, z}, {1.24, .91, 1.17}, i < 3 ? frost : shale, false, 0, 0, side * deg(a));
            }
        }
    }
    return m.parts;
}

Shapes alpineCarShapes() {
    using namespace mountainart;
    Model m{vehicleChassis()};
    // The red waist wraps around the yellow bonnet and open cargo bed.
    m.box({0, 0, 3.6}, {13.82, 6.46, .8}, scarlet, true);
    m.box({2.14, 0, 5.71}, {4.67, 5.96, 3.46}, yellow, true);
    m.box({2.05, 0, 7.59}, {5.27, 6.36, .52}, amber);
    m.box({2.05, 0, 7.91}, {4.93, 6.1, .26}, yellow);
    m.box({5.51, 0, 4.76}, {2.72, 5.87, 1.57}, yellow, true);
    m.box({4.49, 0, 6.35}, {.2, 5.22, 1.68}, soot);
    m.box({4.59, 0, 6.38}, {.22, .23, 1.73}, yellow);
    m.box({6.93, 0, 4.68}, {.17, 3, 1.52}, soot);
    m.box({6.98, 0, 3.4}, {.61, 6.56, .6}, frost);
    m.box({-6.63, 0, 4.65}, {.52, 6.32, 1.34}, amber, true);
    for (int i = -1; i <= 1; ++i) {
        m.box({7.04, 0, 4.69 + i * .39}, {.13, 2.89, .16}, frost);
    }
    for (double side : {-1., 1.}) {
        m.box({-3.55, side * 2.83, 4.59}, {5.92, .65, 1.22}, yellow, true);
        m.box({-3.55, side * 2.83, 5.15}, {6.05, .77, .26}, amber);
        m.box({2.09, side * 3, 6.35}, {3.81, .16, 1.91}, soot);
        m.box({1.67, side * 3.13, 6.35}, {.25, .2, 2.04}, yellow);
        m.box({.68, side * 3.09, 5.05}, {.67, .21, .2}, timber);
        m.box({3.4, side * 3.13, 4.47}, {6.75, .27, 1.11}, scarlet);
        m.box({3.4, side * 3.25, 4.03}, {6.76, .12, .27}, amber);
        m.drum({6.94, side * 2.26, 4.72}, {1.1, 1.1, .27}, amber, false, 90);
        m.drum({7.1, side * 2.26, 4.72}, {.78, .78, .16}, 0xfff2bf, false, 90);
        m.box({-6.96, side * 2.22, 4.07}, {.23, 1, .64}, scarlet);
        for (double x : {-.96, .96}) {
            m.box({x, side * 3.28, 2.63}, {.18, .23, 3.84}, soot);
        }
        for (int i = 0; i < 4; ++i) {
            m.box({0, side * 3.28, 1.12 + i * .91}, {1.81, .26, .18}, frost);
        }
    }
    return m.parts;
}

Shapes alpineCrateShapes() {
    using namespace mountainart;
    Model m;
    constexpr unsigned oak = 0xb36b39, board = 0x94522e, batten = 0xe8aa60;
    // The origin is on the underside for the three different cargo seats.
    m.box({0, 0, 1.74}, {4.6, 3.8, 3.48}, board, true);
    for (int i = -2; i <= 2; ++i) {
        m.box({i * .91, 0, 1.8}, {.84, 3.87, 3.6}, oak);
    }
    const double diagonal = std::hypot(4.42, 2.94);
    for (double side : {-1., 1.}) {
        for (double z : {.17, 3.43}) {
            m.box({0, side * 1.92, z}, {5, .36, .34}, batten);
            m.box({side * 2.31, 0, z}, {.38, 3.48, .34}, batten);
        }
        for (double sign : {-1., 1.}) {
            m.box({side * 2.31, sign * 1.92, 1.8}, {.38, .36, 2.94}, batten);
            m.box({0, side * (2.01 + sign * .02), 1.8}, {diagonal, .14, .32}, batten, false, 0,
                  sign * deg(std::atan2(2.94, 4.42)));
        }
        m.box({side * 2.38, 0, 1.75}, {.23, .38, 3}, batten);
    }
    return m.parts;
}

Shapes alpineSupports(const RailDef& def) {
    using namespace mountainart;
    Model m;
    const auto& ramp = def.paths.front();
    for (double t : {.54, .80}) {
        const auto s = ramp.sample(t * ramp.length);
        const Vec3 base{s.pos.x, s.pos.y, 0};
        const double h = s.pos.z;
        m.drum(base + Vec3{0, 0, h / 2}, {3.94, 3.94, h}, 0xb6bdbc, true);
        m.drum(base + Vec3{0, 0, .24}, {4.38, 4.38, .48}, shale);
        m.drum(base + Vec3{0, 0, h - .44}, {4.26, 4.26, .49}, frost);
        m.box(s.pos - Vec3{0, 0, .23}, {4.58, 6.7, .46}, shade, true, deg(std::atan2(s.tangent.y, s.tangent.x)),
              deg(std::asin(s.tangent.z)));
    }
    return m.parts;
}
} // namespace play
