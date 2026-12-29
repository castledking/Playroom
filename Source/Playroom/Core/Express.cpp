#include "Shapes.h"
#include <utility>

namespace play {
namespace {
constexpr unsigned porcelain = 0xfff8e8, pearl = 0xd3d9db, saffron = 0xffbc14, gold = 0xffd246;
constexpr unsigned signal = 0xd72b29, ruby = 0x9c2230, seal = 0x15263c, pane = 0x164774, glint = 0x75b8db;

struct Express {
    Shapes parts = vehicleChassis();

    void box(Vec3 p, Vec3 size, unsigned color, double angle = 0, bool solid = false) {
        parts.push_back({p, size, color, 0, angle, 0, Form::Box, solid});
    }
    void oval(Vec3 p, Vec3 size, unsigned color, double angle = 0) {
        parts.push_back({p, size, color, 0, angle, 0, Form::Sphere, false});
    }
    void drum(Vec3 p, Vec3 size, unsigned color, double pitch = 0, double roll = 0) {
        parts.push_back({p, size, color, 0, pitch, roll, Form::Cylinder, false});
    }

    // Keep the centre skirt between the wheel cutouts on the common chassis.
    void skirt() {
        box({0, 0, 2.12}, {5.96, 6.54, 1.66}, porcelain);
        for (double side : {-1., 1.}) {
            box({0, side * 3.28, 1.96}, {3.92, .09, .91}, pearl);
            for (int i = -3; i <= 3; ++i) {
                box({i * .5, side * 3.34, 1.96}, {.24, .12, .68}, porcelain, -16);
            }
        }
    }

    void window(double x, double side) {
        box({x, side * 3.145, 6.39}, {1.78, .16, 1.61}, seal);
        box({x, side * 3.23, 6.39}, {1.55, .06, 1.39}, pane);
        box({x, side * 3.27, 6.93}, {1.26, .04, .09}, glint);
    }

    void vestibule(double end) {
        box({6.77 * end, 0, 5.22}, {.24, 2.91, 4.64}, ruby);
        box({6.9 * end, 0, 5.22}, {.16, 2.56, 4.34}, pearl);
        box({7.01 * end, 0, 6.08}, {.11, 1.98, 1.79}, pane);
        box({7.08 * end, 0, 5.22}, {.06, .12, 4.34}, porcelain);
        for (double y : {-2.36, 2.36}) {
            drum({6.87 * end, y, 4.03}, {.52, .52, .23}, ruby, 90);
            drum({7 * end, y, 4.03}, {.33, .33, .08}, 0xff7352, 90);
        }
    }

    void motor() {
        // Wrap the colour bands around the prow. Its footprint narrows
        // ahead of the front axle and leaves the magnetic coupler exposed.
        auto band = [&](double z, double h, double width, unsigned color) {
            box({-1.4, 0, z}, {10.8, width, h}, color, 0, true);
            drum({4, 0, z}, {6.62, width - .01, h - .02}, color);
        };
        band(3.04, 1.12, 6.53, porcelain);
        band(3.71, .23, 6.59, ruby);
        band(4.08, .54, 6.61, signal);
        band(4.51, .35, 6.37, saffron);
        box({-3.4, 0, 6.01}, {6.6, 6.29, 3.19}, saffron, 0, true);
        drum({-.13, 0, 5.17}, {9.24, 4.85, 6.26}, saffron, 0, 90);
        drum({-3.26, 0, 7.53}, {1.22, 6.3, 6.9}, gold, 90);
        box({1.8, 0, 4.52}, {4.4, 5.92, 1.99}, saffron, 0, true);
        box({-3.35, 0, 4.75}, {6.95, 6.51, 1.14}, signal);
        box({2.04, 0, 4.42}, {4.35, 6.48, .86}, signal, -13);
        box({.95, 0, 4.44}, {1.91, 6.44, .32}, signal);

        // The glazing and silver centre rib follow the same sloping nose.
        oval({2.78, 0, 5.44}, {9.51, 6.31, 3.48}, porcelain, -22);
        oval({2.05, 0, 6.57}, {6.04, 6.06, 2.02}, seal, -23);
        oval({2.11, 0, 6.73}, {5.66, 5.82, 1.84}, pane, -23);
        oval({2.56, 0, 6.37}, {8.34, 1.24, 2.35}, pearl, -23);
        oval({2.62, 0, 6.41}, {8.26, .85, 2.37}, porcelain, -23);
        box({-3.55, 0, 8.1}, {4.7, 1.86, .27}, pearl);
        for (int i = 0; i < 5; ++i) {
            box({-5.18 + i * .8, 0, 8.25}, {.38, 1.51, .12}, porcelain);
        }
        for (double side : {-1., 1.}) {
            for (double x : {-5.32, -3.15, -.98}) {
                window(x, side);
            }
            oval({1.85, side * 3.11, 6.16}, {3.39, .39, 1.6}, seal, -19);
            oval({1.85, side * 3.18, 6.16}, {3.04, .31, 1.35}, pane, -19);
            oval({6.22, side * 1.61, 4.92}, {.93, 1.46, .84}, seal, -26);
            oval({6.42, side * 1.65, 4.99}, {.77, 1.18, .64}, 0xffec97, -26);
        }
        vestibule(-1);
    }

    void coach() {
        box({0, 0, 3.06}, {13.6, 6.54, 1.16}, porcelain, 0, true);
        box({0, 0, 3.74}, {13.65, 6.56, .25}, ruby);
        box({0, 0, 4.56}, {13.55, 6.52, 1.54}, signal, 0, true);
        box({0, 0, 6.43}, {13.4, 6.29, 2.24}, saffron, 0, true);
        drum({0, 0, 7.52}, {1.21, 6.31, 13.42}, gold, 90);
        for (double side : {-1., 1.}) {
            for (double x : {-5.35, -3.18, -1.01, 1.16, 3.33}) {
                window(x, side);
            }
            box({5.46, side * 3.22, 5.05}, {1.86, .19, 4.78}, pearl);
            box({5.46, side * 3.33, 5.05}, {1.58, .08, 4.57}, porcelain);
            box({5.46, side * 3.39, 6.12}, {1.24, .07, 1.69}, pane);
            box({5.02, side * 3.4, 4.61}, {.19, .08, .55}, ruby);
            box({0, side * 1.52, 8.06}, {12.72, .28, .13}, saffron);
            vestibule(side);
        }
    }
};
} // namespace

Shapes expressShapes(bool motor) {
    Express train;
    train.skirt();
    if (motor) {
        train.motor();
    } else {
        train.coach();
    }
    return std::move(train.parts);
}
} // namespace play
