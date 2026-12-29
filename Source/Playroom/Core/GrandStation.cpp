#include "Shapes.h"
#include "Rail.h"

namespace play::stationart {
constexpr unsigned cobalt = 0x23418a, blue = 0x365cbe, navy = 0x172955;
constexpr unsigned brass = 0xf3a62d, yellow = 0xffce25, orange = 0xe98418;
constexpr unsigned stone = 0xede6d8, ivory = 0xfff7df;
constexpr unsigned brick = 0xac382c, darkBrick = 0x742824, copper = 0xc4723c, pane = 0x254559;

struct Model {
    Shapes parts;
    void box(Vec3 center, Vec3 size, unsigned color, bool solid = false) {
        parts.push_back({center, size, color, 0, 0, 0, Form::Box, solid});
    }
    void disk(Vec3 center, double diameter, double depth, unsigned color, double pitch = 0, double roll = 0) {
        parts.push_back({center, {diameter, diameter, depth}, color, 0, pitch, roll, Form::Cylinder, false});
    }
    void beam(Vec3 a, Vec3 b, double width, double height, unsigned color, bool solid = false) {
        const Vec3 d = b - a;
        const double yaw = deg(std::atan2(d.y, d.x)), pitch = deg(std::atan2(d.z, std::hypot(d.x, d.y)));
        parts.push_back({(a + b) * .5, {d.length() + .12, width, height}, color, yaw, pitch, 0, Form::Box, solid});
    }
};

// Platform noses sit outside the two through tracks. The left flight has
// steps and the right has a smooth baggage chute with a yellow bin.
void stairs(Model& m, double side) {
    const double y = side * 16.65;
    m.box({4.45, y, .77}, {4.9, 3.55, 1.54}, stone, true);
    m.box({4.45, y, 1.6}, {4.9, 3.62, .2}, ivory);
    m.box({11.4, y, 5.5}, {1.2, 3.2, 11}, orange, true);
    const Vec3 bottom{6.1, y, 1.6}, top{13.3, y, railRise + .3};
    m.beam(bottom - Vec3{0, 0, .5}, top - Vec3{0, 0, .5}, 3.45, .97, brass, true);
    for (double offset : {-1.5, 1.5}) {
        const Vec3 rim{0, offset, .46};
        m.beam(bottom + rim, top + rim, .55, 1.86, yellow);
        m.beam(bottom + rim * 1.05 + Vec3{0, 0, .93}, top + rim * 1.05 + Vec3{0, 0, .93}, .46, .21, brass);
    }
    if (side < 0) {
        for (int i = 0; i < 9; ++i) {
            const Vec3 step = bottom + (top - bottom) * ((i + .5) / 9);
            m.box(step, {.85, 2.64, 1.23}, yellow);
            m.box(step + Vec3{-.4, 0, -.09}, {.1, 2.57, .84}, orange);
        }
        m.box({4.25, -18.15, 3.26}, {4.38, .48, .48}, ivory);
        for (double x : {2.35, 4.25, 6.15}) {
            m.box({x, -18.15, 2.4}, {.42, .42, 1.8}, stone);
        }
    } else {
        m.disk({3.78, y, 1.91}, 2.95, .5, cobalt);
        m.box({3.78, y, 2.82}, {1.15, 1.65, 1.48}, cobalt);
        m.disk({3.78, y, 3.58}, 1.15, 2.03, blue, 0, 90);
        m.beam({3.78, y, 3.58}, {5.3, y, 4.6}, 1.3, .68, cobalt);
        m.box({5.23, y, 4.72}, {1.7, 2.22, .33}, orange);
        for (double dy : {-1., 1.}) {
            m.box({5.23, y + dy, 5.27}, {1.7, .26, 1.38}, yellow);
        }
        m.box({5.99, y, 5.27}, {.26, 2.23, 1.38}, yellow);
    }
}

void concourse(Model& m) {
    // A continuous girder under the transverse track leaves both portals open.
    constexpr double girder = railRise - trainClearance - .1;
    m.box({21.25, 0, railRise - girder / 2}, {18.5, 36.9, girder}, stone, true);
    m.box({18, 0, 5.45}, {8.6, 3.6, 10.9}, brick, true);
    m.box({8, 0, .94}, {11.8, 8.75, 1.88}, stone, true);
    m.box({8, 0, 1.94}, {11.84, 8.86, .2}, ivory);
    for (double side : {-1., 1.}) {
        stairs(m, side);
        m.box({8, side * 3.94, 2.06}, {11.7, .43, .1}, yellow);
        m.box({19.8, side * 16.67, 5.43}, {1.86, 2.55, 10.86}, brass, true);
        m.box({19.8, side * 16.67, .46}, {2.58, 3.13, .92}, yellow);
        m.box({13.95, side * 4, 5.46}, {1.7, 1.84, 10.92}, stone, true);
        m.box({14, side * 4, 9.87}, {1.9, 2.08, 1.96}, ivory);
        // Indicator placards above the tunnels.
        m.box({11.84, side * halfRun, 11.5}, {.52, 3.7, 1.25}, brass);
        m.box({11.53, side * halfRun, 11.5}, {.17, 2.92, .79}, navy);
        for (double dy : {-.6, .6}) {
            m.disk({11.4, side * halfRun + dy, 11.5}, .44, .19, dy < 0 ? yellow : ivory, 90);
        }
    }
    // Glazed ticket desk and a bench on the island platform.
    m.box({13.4, 0, 5.4}, {1.3, 6, 6.8}, brick, true);
    m.box({12.7, 0, 6.33}, {.5, 5.1, 3.48}, ivory);
    m.box({12.39, 0, 6.33}, {.27, 4.51, 2.93}, pane);
    m.box({12.21, 0, 6.33}, {.25, .31, 2.93}, stone);
    m.box({11.98, 0, 4.61}, {1.9, 5.6, .48}, cobalt);
    m.box({12.64, 0, 8.52}, {2.65, 6.6, .48}, copper);
    m.box({5.93, 0, 3.38}, {4.75, 1.86, .54}, cobalt);
    m.box({5.93, -.83, 4.24}, {4.75, .32, 2.1}, blue);
    for (double x : {4.2, 7.66}) {
        m.box({x, 0, 2.59}, {.57, 1.7, 1.16}, navy);
    }
    // Open balustrade along the boarding edge, between the two flights.
    m.box({12.32, 0, 14.34}, {.65, 29.25, .64}, ivory);
    for (int i = -3; i <= 3; ++i) {
        m.box({12.32, i * 4.8, 13.23}, {.65, .65, 2.55}, stone);
    }
}

void hall(Model& m, double side) {
    // The pair of brick lift halls straddle the two rear exits.
    const double y = side * 11.42;
    for (double post : {3.9, 16.65}) {
        m.box({31.45, side * post, 5.44}, {10.6, 2.17, 10.88}, brick, true);
        m.box({31.45, side * post, .63}, {11.32, 2.5, 1.26}, darkBrick);
        m.box({31.45, side * post, 10.44}, {11.11, 2.45, .86}, darkBrick);
    }
    m.box({31.45, side * 10.33, 11.48}, {11.24, 15.1, 1.2}, brick, true);
    m.box({31.45, side * 10.33, 12.03}, {11.44, 15.55, .52}, stone);
    m.box({32.6, y, 17.76}, {8.7, 12.62, 11.07}, brick, true);
    m.box({32.6, y, 23}, {9.4, 13.35, .8}, darkBrick);
    // A pair of barrel roofs with raised copper seams.
    m.box({32.6, y, 23.74}, {7.65, 12.62, .88}, brick);
    m.box({32.6, y, 24.34}, {5.32, 12.62, .55}, brick);
    auto roof = [&](double t) { return Vec3{32.6 + 5 * t, y, 23.38 + 1.77 * (1 - t * t)}; };
    for (int i = -4; i < 4; ++i) {
        const auto a = roof(i / 4.), b = roof((i + 1) / 4.);
        m.beam(a, b, 13.55, .84, copper, true);
        if (i % 2 != 0) {
            m.box(a + Vec3{0, 0, .4}, {.21, 13.45, .22}, darkBrick);
        }
    }
    // Rounded sash windows on the lateral face and at the rear.
    for (int i = -1; i <= 1; ++i) {
        const double x = 32.6 + 2.63 * i, wall = side * 17.75;
        m.box({x, wall, 17.61}, {1.85, .36, 5.45}, darkBrick);
        m.disk({x, wall, 20.34}, 1.85, .36, darkBrick, 0, 90);
        m.box({x, wall + side * .18, 17.74}, {1.42, .17, 5.01}, pane);
        m.disk({x, wall + side * .18, 20.25}, 1.42, .17, pane, 0, 90);
        m.box({x, wall + side * .3, 19.47}, {1.51, .14, .25}, stone);
    }
    m.box({32.6, side * 17.91, 14.8}, {8.39, .6, .45}, stone);
    // Recessed masonry bays on the two outside piers.
    for (double x : {28.19, 31.45, 34.71}) {
        m.box({x, side * 17.75, 5.59}, {2.62, .32, 7.41}, darkBrick);
        m.box({x, side * 17.93, 5.59}, {2.09, .16, 6.65}, brick);
    }
    for (double dy : {-3.57, 0., 3.57}) {
        m.box({37.1, y + dy, 17.76}, {.45, 2.77, 5.86}, darkBrick);
        m.disk({37.1, y + dy, 20.69}, 2.77, .45, darkBrick, 90);
        m.box({37.36, y + dy, 17.95}, {.18, 2.12, 5.45}, pane);
        m.disk({37.36, y + dy, 20.68}, 2.12, .18, pane, 90);
        m.box({37.5, y + dy, 19.36}, {.18, 2.2, .26}, stone);
    }
    // Recessed doors, a glazed fanlight and a bright lift car on one side.
    m.box({28.15, y, 16.1}, {.56, 7.65, 7.99}, darkBrick);
    m.disk({28.15, y, 20.1}, 7.65, .56, darkBrick, 90);
    m.disk({27.81, y, 20.1}, 5.97, .28, pane, 90);
    m.box({27.66, y, 16.16}, {.34, 5.91, 7.86}, pane);
    m.box({27.29, y, 20.02}, {.46, 6.34, .34}, ivory);
    m.box({27.29, y, 21.46}, {.46, .3, 2.76}, ivory);
    for (double j : {-1., 1.}) {
        m.box({27.22, y + j * 3.44, 16.21}, {1.06, .8, 8.08}, cobalt);
        m.box({27.09, y + j * 1.47, 15.02}, {.7, 2.81, 5.61}, side > 0 ? yellow : copper);
        m.box({26.68, y + j * 1.47, 16.14}, {.22, 1.92, 1.85}, side > 0 ? brass : pane);
    }
}

// Open bowstring canopy. The transverse purlins are above the upper train's
// clearance envelope even at the shoulders of the arch.
void canopy(Model& m) {
    auto arch = [](double x, double t) { return Vec3{x, 13.3 * t, 23.83 + 6.36 * (1 - t * t)}; };
    for (double x : {14.04, 25.96}) {
        for (double side : {-1., 1.}) {
            const double y = side * 13.3;
            m.box({x, y, 17.92}, {1.4, 1.52, 11.84}, cobalt, true);
            m.box({x, y, 12.66}, {1.97, 2.03, 1.32}, blue);
            m.box({x, y, 23.58}, {1.86, 2.05, 1.35}, blue);
            m.box({x, y - side * 1.37, 21.32}, {.87, 3.62, .56}, cobalt);
            m.disk({x, y - side * 2.56, 20.71}, .56, .87, navy);
            m.disk({x, y - side * 2.56, 20.14}, 1.43, .57, brass);
            m.disk({x, y - side * 2.56, 19.76}, 1.95, .4, brass);
            m.disk({x, y - side * 2.56, 19.41}, .92, .4, ivory);
        }
        m.box({x, 0, 23.92}, {1.22, 26.6, 1.43}, cobalt, true);
        for (int i = -8; i < 8; ++i) {
            m.beam(arch(x, i / 8.), arch(x, (i + 1) / 8.), 1.51, 1.22, blue);
        }
    }
    for (double t : {-1., -.5, 0., .5, 1.}) {
        m.box(arch(20, t), {12.87, 1.01, 1.01}, cobalt, true);
    }

    // Enamel clock, brass bezel, quarter markers and a winged sun badge.
    constexpr double z = 27.35;
    m.disk({13.82, 0, z}, 6.83, 1.35, cobalt, 90);
    m.disk({13.07, 0, z}, 5.68, .53, brass, 90);
    m.disk({12.75, 0, z}, 4.76, .34, ivory, 90);
    for (int i = 0; i < 12; ++i) {
        const Vec3 n{0, std::sin(rad(30 * i)), std::cos(rad(30 * i))};
        const Vec3 center{12.51, 0, z};
        m.beam(center + n * (i % 3 ? 1.91 : 1.68), center + n * 2.12, .16, .17, navy);
    }
    m.beam({12.36, 0, z}, {12.36, -1.08, z + .87}, .19, .35, navy);
    m.beam({12.36, 0, z}, {12.36, 1.58, z + .91}, .19, .24, navy);
    m.disk({12.19, 0, z}, .63, .22, brass, 90);
    m.box({13.24, 0, 23.75}, {.94, 11.64, 1.88}, navy);
    m.box({12.7, 0, 23.75}, {.32, 10.93, 1.41}, brick);
    m.disk({12.38, 0, 23.75}, 1.16, .42, yellow, 90);
    for (double side : {-1., 1.}) {
        m.box({12.42, side * 2.95, 23.99}, {.33, 4.04, .26}, brass);
        m.box({12.42, side * 2.27, 23.54}, {.33, 2.68, .23}, brass);
    }
}
} // namespace play::stationart

namespace play {
Shapes grandStationShapes() {
    using namespace stationart;
    Model m;
    concourse(m);
    hall(m, -1);
    hall(m, 1);
    canopy(m);
    return m.parts;
}
} // namespace play
