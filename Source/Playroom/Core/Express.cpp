#include "Shapes.h"
#include <utility>

namespace play {
namespace {
constexpr unsigned porcelain = 0xfff8e8, pearl = 0xd3d9db, saffron = 0xffbc14, gold = 0xffd246;
constexpr unsigned signal = 0xd72b29, ruby = 0x9c2230, seal = 0x15263c, pane = 0x164774, glint = 0x75b8db;

struct TrainBody {
    Shapes parts;

    explicit TrainBody(Chassis style = Chassis::Standard) : parts(vehicleChassis(style)) {}

    void box(Vec3 p, Vec3 size, unsigned color, double angle = 0, bool solid = false) {
        parts.push_back({p, size, color, 0, angle, 0, Form::Box, solid});
    }
    void oval(Vec3 p, Vec3 size, unsigned color, double angle = 0) {
        parts.push_back({p, size, color, 0, angle, 0, Form::Sphere, false});
    }
    void drum(Vec3 p, Vec3 size, unsigned color, double pitch = 0, double roll = 0) {
        parts.push_back({p, size, color, 0, pitch, roll, Form::Cylinder, false});
    }
};

struct Express : TrainBody {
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

struct Streamliner : TrainBody {
    using TrainBody::TrainBody;
    static constexpr unsigned alloy = 0xd2d5d9, chrome = 0xf0f2f6, steel = 0x919aa8;
    static constexpr unsigned cobalt = 0x2758b9, midnight = 0x192336, glass = 0x263348;
    static constexpr double shoulder = 4.1, rear = -6.72, roofStart = 2.97;

    // The sill and wraparound stripe share a datum on both cars. A deep
    // silver skirt covers the axle ends but leaves the wheel treads visible.
    void shell(bool motor) {
        auto band = [&](double low, double high, double width, unsigned color, double end, bool solid = false) {
            const double front = motor ? end : -rear;
            const double z = (low + high) / 2, h = high - low;
            box({(front + rear) / 2, 0, z}, {front - rear, width, h}, color, 0, solid);
            if (motor) {
                drum({front, 0, z}, {width, width - .01, h - .01}, color);
            }
        };
        band(1.08, 1.31, 6.72, steel, shoulder);
        band(1.31, 2.74, 6.78, 0xaab1bc, shoulder);
        band(2.74, 2.89, 6.83, steel, shoulder);
        band(2.89, 3.52, 6.88, cobalt, shoulder);
        band(3.52, 3.63, 6.8, chrome, shoulder);
        band(3.63, 5.32, 6.62, alloy, shoulder, true);
        band(5.32, 5.48, 6.7, chrome, shoulder - .06);
        band(5.48, 6.89, 6.36, motor ? glass : alloy, roofStart, true);
        band(6.89, 7.09, 6.54, chrome, roofStart);
        for (double side : {-1., 1.}) {
            for (double x : {-4.5, 4.5}) {
                box({motor && x > 0 ? 2.98 : x, side * 3.4, 1.71}, {2.38, .05, .18}, steel);
            }
        }
    }

    void vestibule(double end) {
        box({6.77 * end, 0, 5.13}, {.16, 2.88, 3.69}, steel);
        box({6.87 * end, 0, 5.13}, {.12, 2.48, 3.44}, alloy);
        box({6.95 * end, 0, 5.97}, {.08, 1.85, 1.32}, pane);
        for (double y : {-2.25, 2.25}) {
            drum({6.76 * end, y, 4.13}, {.49, .49, .2}, signal, 90);
        }
    }

    void cab() {
        // The windscreen leans back from the rounded nose to the roof edge.
        // Project the rake onto the normal of each facet so it eases into
        // vertical side glass. Silver posts mark the joints between panes.
        constexpr double bottom = 5.48, top = 6.89, offset = shoulder - roofStart - .10;
        constexpr double mid = roofStart + offset / 2;
        for (int i = -3; i <= 3; ++i) {
            const double yaw = 30. * i;
            const double rake = std::atan(offset * std::cos(rad(yaw)) / (top - bottom));
            const double height = (top - bottom) / std::cos(rake);
            const Vec3 at{mid, 0, (bottom + top) / 2};
            if (std::abs(i) < 3) {
                parts.push_back({at + Vec3{3.09, 0, 0}.rotated(yaw),
                                 {.22, 1.86, height + .05},
                                 midnight,
                                 yaw,
                                 deg(rake),
                                 0,
                                 Form::Box,
                                 false});
            }
            if (i < 3) {
                const double angle = yaw + 15;
                parts.push_back({at + Vec3{3.27, 0, 0}.rotated(angle),
                                 {.33, .22, std::hypot(offset, top - bottom) + .06},
                                 chrome,
                                 0,
                                 deg(std::atan(offset / (top - bottom))),
                                 0,
                                 Form::Box,
                                 false});
            }
        }
        for (double side : {-1., 1.}) {
            // Only the cab has glazing. The trailing panel carries one long
            // recessed intake and a pair of narrow horizontal vanes.
            box({-2.66, side * 3.17, 6.18}, {8.12, .2, 1.42}, alloy);
            box({2.42, side * 3.20, 6.18}, {2.06, .10, 1.38}, midnight);
            box({3.4, side * 3.23, 6.18}, {.16, .12, 1.44}, chrome);
            box({-3.17, side * 3.32, 4.57}, {4.62, .06, .64}, steel);
            for (double z : {4.43, 4.69}) {
                box({-3.17, side * 3.36, z}, {4.42, .05, .11}, 0x495161);
            }
            box({3.5, side * 3.31, 4.05}, {1.55, .08, .14}, chrome);
        }
        drum({7.41, 0, 4.54}, {1.08, 1.08, .23}, steel, 90);
        drum({7.54, 0, 4.54}, {.76, .76, .12}, 0xffe8a5, 90);

        const double roofMid = (roofStart + rear) / 2;
        drum({roofMid, 0, 7.03}, {2.16, 6.51, roofStart - rear}, alloy, 90);
        oval({roofStart, 0, 7.03}, {6.54, 6.51, 2.16}, alloy);
        // Raised equipment hatch with a recessed circular fan behind the
        // smooth cab fairing, readable from the overhead building camera.
        box({-3.23, 0, 7.77}, {6.5, 5.33, .59}, steel);
        box({-3.23, 0, 7.94}, {6.37, 5.22, .48}, chrome);
        drum({-3.84, 0, 8.21}, {2.17, 2.17, .12}, steel);
        drum({-3.84, 0, 8.28}, {1.68, 1.68, .08}, midnight);
        drum({-3.84, 0, 8.34}, {.67, .67, .11}, alloy);
        for (double side : {-1., 1.}) {
            drum({-1.17, side * 1.45, 8.2}, {.34, .34, .09}, steel);
        }
        box({2.02, 0, 8.055}, {2.86, 1.58, .19}, chrome);
        oval({3.93, 0, 7.92}, {2.07, 1.27, .49}, chrome, -10);
        vestibule(-1);
    }

    void coach() {
        // A raised observation roof with four dark clerestory windows on
        // each side. The fluted sides and sun medallion identify the trailer.
        box({0, 0, 7.15}, {13.31, 6.23, .21}, steel);
        drum({0, 0, 7.19}, {2.42, 5.43, 12.33}, chrome, 90);
        for (double side : {-1., 1.}) {
            for (double x : {-4.35, -1.45, 1.45, 4.35}) {
                parts.push_back(
                    {{x, side * 2.05, 7.94}, {1.82, 1.36, .14}, midnight, 0, 0, side * 30, Form::Box, false});
            }
            for (double z : {3.98, 4.43, 4.88, 5.33}) {
                box({0, side * 3.32, z}, {12.12, .1, .17}, steel);
            }
            for (int i = -2; i <= 2; ++i) {
                const double x = i * 2.4;
                box({x, side * 3.2, 6.17}, {1.96, .09, 1.02}, midnight);
            }
            box({0, side * 3.39, 4.63}, {3.93, .1, .29}, ruby);
            drum({0, side * 3.43, 4.63}, {1.79, 1.79, .13}, ruby, 0, 90);
            drum({0, side * 3.51, 4.63}, {1.35, 1.35, .1}, saffron, 0, 90);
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

Shapes silverShapes(bool motor) {
    Streamliner train(motor ? Chassis::SilverCab : Chassis::SilverCoach);
    train.shell(motor);
    if (motor) {
        train.cab();
    } else {
        train.coach();
    }
    return std::move(train.parts);
}
} // namespace play
