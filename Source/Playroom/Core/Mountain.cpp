#include "Shapes.h"
#include "Rail.h"

namespace play::mountainart {
constexpr double summit = railRise * 3;
constexpr unsigned spruce = 0x145849, moss = 0x20735b, shade = 0x114737;
constexpr unsigned shale = 0x788d8a, frost = 0xb2c6c5, snow = 0xf4faf0;
constexpr unsigned timber = 0x774126, plaster = 0xffe4a6, tile = 0xcc632b, pane = 0x277089;

struct Model {
    Shapes parts;

    void box(Vec3 p, Vec3 size, unsigned color, bool solid = false, double yaw = 0, double pitch = 0) {
        parts.push_back({p, size, color, yaw, pitch, 0, Form::Box, solid});
    }
    void rock(Vec3 p, Vec3 size, unsigned color, bool solid = false) {
        parts.push_back({p, size, color, 0, 0, 0, Form::Sphere, solid});
    }
    void drum(Vec3 p, Vec3 size, unsigned color, bool solid = false) {
        parts.push_back({p, size, color, 0, 0, 0, Form::Cylinder, solid});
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
    // Broad courses under the terminal recede into narrower fractured ridges.
    m.drum({20, 5, 7}, {27, 29, 14}, shade, true);
    m.drum({21, 6, 18}, {25, 27, 18}, spruce, true);
    m.drum({22, 6, 29}, {23, 24, 13}, spruce, true);
    auto ridge = [&](double x, double y, double h, double yaw, unsigned color) {
        m.box({x, y, h * .45}, {6.2, 6, h * .9}, color, true, yaw);
        m.box({x, y, h * .52}, {4.3, 6.3, h * .84}, moss, false, yaw + 12, -7);
        m.rock({x, y, h * .87}, {7, 6.8, h * .26}, color);
    };
    ridge(7.4, -1, 20, 17, moss);
    ridge(10.5, -5, 15, -14, spruce);
    ridge(15.5, -5.7, 27, 25, shade);
    ridge(20, -4.7, 34, -20, spruce);
    ridge(25, -5.5, 24, 33, moss);
    ridge(30, -3, 31, 12, spruce);
    ridge(30.8, 4, 27, -12, shade);
    ridge(30.5, 11.5, 32, 17, spruce);
    ridge(26.2, 16.2, 34, -25, moss);
    ridge(18.5, 16, 32, 14, shade);
    ridge(10, 15.6, 30, -16, spruce);
    ridge(7, 8, 26, 27, moss);
    m.rock({6, -5.6, 4.5}, {11.6, 12, 5}, moss);
    m.drum({6, -5.6, 2.3}, {11.6, 12, 4.6}, spruce, true);
    fir(m, {4.1, -6.4, 5.5}, 9, false);
    fir(m, {8.2, -8.2, 5.3}, 7.6, false);
    m.rock({8.1, -.5, 21.7}, {9.6, 9.4, 6.2}, spruce, true);
    for (double dx : {-1.5, 0., 1.5}) {
        m.rock({7 + dx, -2.8, 24}, {2.6, 3, 3.9 - std::abs(dx)}, 0x399446);
    }

    // Exposed granite and pockets of snow flank the lodge on the approach side.
    m.rock({11.5, 11.6, 31.5}, {15, 18, 8.8}, spruce, true);
    m.rock({11.2, 12, 35.6}, {13.4, 15, 9.2}, shale, true);
    m.rock({10.6, 12, 38.7}, {11.8, 14, 7}, frost, true);
    m.rock({10.6, 12, 40.3}, {11.9, 13.7, 4.3}, snow);
    for (double y : {7.6, 12., 16.4}) {
        m.rock({6.5, y, 37.2}, {4.1, 5.4, 5.5}, shale);
        m.rock({6.5, y, 39.3}, {4.2, 5.5, 2.1}, snow);
    }
    fir(m, {11.7, 10, 41.3}, 10.8, true);
    fir(m, {9, 15.6, 40.7}, 8.6, true);
}

void lodge(Model& m) {
    constexpr double x = 24, y = 12.5;
    constexpr double sill = summit + .3, eave = sill + 12, peak = eave + 6.3;
    m.box({x, y, sill - .65}, {17.5, 15.6, 1.3}, shale, true);
    m.box({x, y, sill + 6}, {12, 10.6, 12}, plaster, true);
    m.box({x, y, eave}, {8.4, 10.5, 8.4}, plaster, true, 0, 45);
    for (double z : {sill + .5, sill + 6, eave}) {
        m.box({x, y, z}, {12.6, 11, .73}, timber);
    }
    for (double side : {-1., 1.}) {
        const double face = y + side * 5.4;
        for (double dx : {-5.8, 0., 5.8}) {
            m.box({x + dx, face, sill + 6}, {.5, .48, 12}, timber);
        }
        // Two storeys of painted sash windows and an inset timber door facing the rails.
        for (double z : {sill + 3.2, sill + 9}) {
            for (double dx : {-2.85, 2.85}) {
                if (side < 0 && dx < 0 && z < sill + 6) {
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
    m.box({x - 2.85, y - 5.45, sill + 2.49}, {3.35, .5, 4.98}, timber);
    m.box({x - 2.85, y - 5.75, sill + 3.55}, {2.4, .17, 1.9}, pane);
    m.rock({x - 1.8, y - 5.81, sill + 1.95}, {.52, .52, .52}, 0xffbd42);
    m.box({x, y, peak}, {1, 13.1, .9}, tile);
    m.box({x + 3.5, y + 2.5, peak - 1.84}, {1.95, 2.1, 5.4}, 0xb7442c);
    m.box({x + 3.5, y + 2.5, peak + .85}, {2.42, 2.57, .65}, 0x8d3224);
}
} // namespace play::mountainart

namespace play {
Shapes mountainShapes() {
    using namespace mountainart;
    Model m;
    hillside(m);
    // The rail recipe supplies the bed and stop. Support the overhanging approach from below.
    m.box({16, 0, summit - .88}, {32, 9.2, 1.76}, shade, true);
    m.beam({3, 0, summit - 2.5}, {15, 0, summit - 11}, 7.8, 2.4, spruce, true);
    lodge(m);
    return m.parts;
}
} // namespace play
