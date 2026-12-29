#include "Shapes.h"

namespace play::cityart {
constexpr unsigned brick = 0xb4372d, red = 0xe74a30, blue = 0x28499e, navy = 0x192f63;
constexpr unsigned yellow = 0xffd124, gold = 0xe8a71b, cream = 0xffedb4;
constexpr unsigned teal = 0x087e72, mint = 0x52b49b, glass = 0x193950;
constexpr unsigned stone = 0x9aa7b5, steel = 0xb5c3c4, slate = 0x57677a;

struct Model {
    Shapes parts;
    void box(Vec3 p, Vec3 size, unsigned tint, bool solid = false, double yaw = 0, double roll = 0) {
        parts.push_back({p, size, tint, yaw, 0, roll, Form::Box, solid});
    }
    void drum(Vec3 p, double diameter, double height, unsigned tint, bool solid = false) {
        parts.push_back({p, {diameter, diameter, height}, tint, 0, 0, 0, Form::Cylinder, solid});
    }
    void disc(Vec3 p, double diameter, double depth, unsigned tint) {
        parts.push_back({p, {diameter, diameter, depth}, tint, 0, 90, 0, Form::Cylinder, false});
    }
};

// The red canopy projects toward the intersection. Its skylight and both mouths
// stay open, with the same clearance all the way to the back of the block.
void arcade(Model& m) {
    for (double side : {-1., 1.}) {
        m.box({27, side * 5.86, 6}, {21, 1.52, 12}, brick, true);
        m.box({27, side * 5.91, 12.15}, {21, 1.68, .7}, red);
        m.box({27, side * 5.2, 2}, {19.6, .3, 1.2}, navy);
        for (double x : {16.9, 37.1}) {
            m.box({x, side * 5.99, 5.75}, {1.8, 1.82, 11.5}, red, true);
            m.box({x, side * 5.98, .6}, {1.66, 1.93, 1.2}, brick);
            m.box({x, side * 4.95, 11.72}, {1.7, 1.26, 1.26}, red, false, 0, 45);
        }
        m.box({19.55, side * 3.79, 12.17}, {4.3, 3.2, 1.16}, brick);
    }
    for (double x : {16.9, 37.1}) {
        m.box({x, 0, 11.98}, {1.72, 13.62, 1.12}, red, true);
    }
    m.box({28.95, 0, 12.2}, {15.1, 11, 1.4}, brick, true);
    for (double x : {23., 28., 33.}) {
        m.box({x, 0, 11.44}, {1.15, 4.6, .16}, cream);
    }
}

void offices(Model& m) {
    m.box({28.5, 0, 20.8}, {13, 12.1, 16.2}, brick, true);
    // Projecting blue cornices separate the two banks of arched windows.
    for (double z : {13., 21., 29.}) {
        m.box({28.5, 0, z - .36}, {13.65, 12.42, .68}, navy);
        m.box({28.5, 0, z + .28}, {14.2, 12.84, .78}, blue);
    }
    for (double side : {-1., 1.}) {
        auto face = [side](double offset, double y, double z) { return Vec3{28.5 + side * (6.5 + offset), y, z}; };
        for (double z : {17., 25.}) {
            m.box(face(.12, 0, z), {.42, 10.32, 5.56}, yellow);
            for (double y : {-3.22, 0., 3.22}) {
                m.box(face(.36, y, z - .43), {.18, 2.16, 3.03}, glass);
                m.disc(face(.36, y, z + 1.07), 2.16, .18, glass);
                m.box(face(.46, y, z + .86), {.11, 2.2, .22}, slate);
                m.box(face(.48, y, z - 1.86), {.24, 2.62, .28}, gold);
            }
        }
        // Vented roof boxes with diagonal ribs on the near and far faces.
        m.box({26.3, side * 2.68, 31.12}, {5.6, 5.06, 3.1}, teal, true);
        m.box({26.3, side * 2.68, 32.75}, {5.8, 5.19, .34}, yellow);
        for (double x : {23.46, 29.14}) {
            for (double angle : {-31., 31.}) {
                m.box({x, side * 2.68, 31.13}, {.2, 4.9, .34}, mint, false, 0, angle);
            }
        }
        m.box({32.5, side * 2.68, 29.79}, {2.9, 3.72, .32}, navy);
        for (double dx : {-.9, 0., .9}) {
            m.box({32.5 + dx, side * 2.68, 29.96}, {.4, 3.72, .22}, blue);
        }
    }
}

void dispatch(Model& m) {
    m.box({28.6, -11.88, 6}, {14, 11.72, 10.8}, stone, true);
    m.box({28.6, -11.92, 11.58}, {15.42, 12.84, 1.08}, blue);
    m.box({28.6, -11.92, 11}, {14.75, 12.24, .46}, navy);
    for (double side : {-1., 1.}) {
        const double face = 28.6 + side * 7;
        m.box({face, -14.38, 4.27}, {.49, 4.66, 6.28}, slate);
        m.box({face, -9.16, 5.55}, {.53, 4.18, 8.7}, navy);
        m.box({face + side * .29, -9.16, 5.43}, {.2, 3.44, 7.8}, glass);
        m.disc({face + side * .22, -14.38, 9.13}, 2.54, .4, navy);
        for (double angle : {0., 60., 120.}) {
            m.box({face + side * .49, -14.38, 9.13}, {.24, 1.82, .56}, yellow, false, 0, angle);
        }
        for (double z : {1.9, 3.1, 4.3, 5.5, 6.7}) {
            m.box({face + side * .28, -14.38, z}, {.18, 4.34, .93}, steel);
        }
        for (double y : {-17.27, -11.82}) {
            m.box({face + side * .31, y, 5.92}, {.86, .91, 10.2}, stone);
            m.box({face + side * .32, y, 9.48}, {1.12, 1.2, .78}, steel);
        }
        for (double x : {25.1, 32.1}) {
            m.box({x, side * 17.76, 5.98}, {5.1, .32, 6.8}, glass);
            m.box({x, side * 17.95, 5.98}, {.43, .24, 6.87}, steel);
            m.box({x, side * 17.96, 7.37}, {5.12, .25, .48}, steel);
        }
    }
    // A raised traffic signal, with the arrow bent toward the tunnel.
    m.box({28.2, -9.16, 17.92}, {11.3, 5.85, 11.8}, slate, true);
    m.box({28.2, -9.16, 23.93}, {11.98, 6.25, .76}, yellow);
    m.box({22.39, -9.16, 18.36}, {.58, 4.41, 9.65}, navy);
    m.box({22, -9.16, 18.36}, {.27, 3.77, 9.12}, steel);
    for (double z : {21.29, 19.1, 16.91}) {
        m.box({21.8, -9.46, z}, {.23, 1.12, 1.85}, red);
    }
    m.box({21.78, -8.94, 15.79}, {.28, 1.97, 1.14}, red, false, 0, 28);
    m.box({21.74, -8.01, 15.43}, {.32, 1.46, 1.46}, red, false, 0, 45);
    for (double z : {14.3, 18.2, 22.1}) {
        m.box({28.2, -12.1, z}, {9.1, .33, 2.06}, glass);
    }
    m.drum({28.2, -9.16, 24.62}, 3.9, .77, gold);
    m.drum({28.2, -9.16, 25.63}, 2.58, 1.37, red);
}

void theatre(Model& m) {
    m.box({28.6, 11.88, 6}, {14, 11.72, 10.8}, teal, true);
    for (double side : {-1., 1.}) {
        const double face = 28.6 + side * 7;
        m.box({face + side * .13, 11.88, 5.13}, {.46, 9.07, 7.91}, glass);
        for (double y : {8., 11.88, 15.76}) {
            m.box({face + side * .41, y, 5.12}, {.25, .39, 7.98}, mint);
        }
        m.box({face + side * .44, 11.88, 7.36}, {.24, 8.8, .35}, mint);
        m.box({face + side * .87, 11.88, 9.77}, {2.5, 10.7, 1.19}, mint);
        for (int i = -3; i <= 3; ++i) {
            m.disc({face + side * 2.15, 11.88 + i * 1.4, 9.76}, .65, .18, cream);
        }
        for (double y : {11.24, 12.52}) {
            m.box({face + side * .59, y, 4.18}, {.34, .3, 1.8}, yellow);
        }
        m.box({face + side * .93, 11.88, 1.06}, {2.18, 9.41, .62}, teal);
    }

    // Three progressively smaller drums with wraparound cream lights. Each
    // collar overhangs the drum, like the lip of a separate moulded piece.
    auto tier = [&](double base, double height, double radius, int panes) {
        const double mid = base + height / 2;
        m.drum({27.5, 12.1, mid}, radius * 2, height, yellow, true);
        m.drum({27.5, 12.1, base}, radius * 2 + 1.12, .92, yellow);
        m.drum({27.5, 12.1, base - .54}, radius * 2 + .63, .32, gold);
        for (int i = 0; i < panes; ++i) {
            const double yaw = (i + .5) * 360. / panes;
            const Vec3 center{27.5, 12.1, mid};
            m.box(center + Vec3{radius, 0, 0}.rotated(yaw), {.22, 1.29 * pi * radius / panes, height - 2.07},
                  cream, false, yaw);
        }
        for (double sign : {-1., 1.}) {
            m.disc({27.5 + sign * (radius + .33), 12.1, base}, 2.21, .71, gold);
            m.disc({27.5 + sign * (radius + .69), 12.1, base}, 1.49, .23, yellow);
        }
    };
    tier(11.4, 8.3, 5.68, 12);
    tier(19.7, 8.3, 5.19, 12);
    tier(28, 6.8, 4.59, 10);
    m.drum({27.5, 12.1, 34.7}, 9.64, .85, gold);
    m.parts.push_back({{27.5, 12.1, 34.92}, {9.42, 9.42, 8.34}, yellow, 0, 0, 0, Form::Sphere, true});
    m.drum({27.5, 12.1, 38.93}, 3.51, .95, gold);
    m.drum({27.5, 12.1, 39.92}, 2.41, 1.28, yellow);
    m.drum({27.5, 12.1, 41.63}, 1.19, 2.54, gold, true);
    m.parts.push_back({{27.5, 12.1, 43}, {1.92, 1.92, 2}, yellow, 0, 0, 0, Form::Sphere, true});
}
} // namespace play::cityart

namespace play {
Shapes cityCenterShapes() {
    cityart::Model model;
    for (double side : {-1., 1.}) {
        model.box({27.45, side * 11.79, .44}, {20.6, 13.38, .88}, cityart::steel, true);
        model.box({27.45, side * 11.79, .16}, {20.67, 13.41, .32}, cityart::slate);
    }
    cityart::arcade(model);
    cityart::offices(model);
    cityart::dispatch(model);
    cityart::theatre(model);
    return model.parts;
}
} // namespace play
