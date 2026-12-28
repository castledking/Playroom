#include "Shapes.h"
#include <utility>

namespace play {
namespace {
// A tabletop set with a sloping face. The caller is on the -Y side.
constexpr unsigned cherry = 0x992c2c, enamel = 0x7b2023, wine = 0x50191e;
constexpr unsigned rubber = 0x302326, bakelite = 0x362e2a, brass = 0xba8c4b, ivory = 0xffedc7;

struct Phone {
    Shapes parts;

    void box(Vec3 p, Vec3 size, unsigned color, bool solid = false, double roll = 0) {
        parts.push_back({p, size, color, 0, 0, roll, Form::Box, solid});
    }
    void oval(Vec3 p, Vec3 size, unsigned color, double pitch = 0) {
        parts.push_back({p, size, color, 0, pitch, 0, Form::Sphere, false});
    }
    void drum(Vec3 p, double diameter, double height, unsigned color, double pitch = 0, bool solid = false) {
        parts.push_back({p, {diameter, diameter, height}, color, 0, pitch, 0, Form::Cylinder, solid});
    }
    void tube(Vec3 a, Vec3 b, double diameter, unsigned color) {
        const Vec3 d = b - a;
        const double yaw = deg(std::atan2(d.y, d.x)), pitch = deg(std::atan2(-std::hypot(d.x, d.y), d.z));
        parts.push_back({(a + b) * .5,
                         {diameter, diameter, d.length() + diameter * .23},
                         color,
                         yaw,
                         pitch,
                         0,
                         Form::Cylinder,
                         false});
    }

    // The main box carries the collision. Cylindrical corners round the moulding.
    void caseLayer(Vec3 p, Vec3 size, double radius, unsigned color, bool solid = false) {
        const double dx = size.x / 2 - radius, dy = size.y / 2 - radius;
        box(p, {2 * dx, size.y, size.z}, color, solid);
        box(p, {size.x, 2 * dy, size.z - .02}, color, solid);
        for (double x : {-dx, dx}) {
            for (double y : {-dy, dy}) {
                drum(p + Vec3{x, y, 0}, radius * 2, size.z - .04, color);
            }
        }
    }
};

constexpr double slope = 30;
Vec3 onFace(double x, double y, double z) {
    // Tangent and outward normal are the local Y and Z axes after a -30 degree roll.
    const double c = std::cos(rad(slope)), s = std::sin(rad(slope));
    return {x, -3.2 + c * y - s * z, 7.12 + s * y + c * z};
}

void housing(Phone& m) {
    m.caseLayer({0, 0, .36}, {17.8, 20.4, .72}, 2.2, rubber, true);
    m.caseLayer({0, 0, 1.04}, {18.7, 21.3, .8}, 2.4, wine);
    m.caseLayer({0, 0, 1.49}, {18.55, 21.15, .16}, 2.35, brass);
    m.caseLayer({0, 0, 2.39}, {18.3, 20.9, 1.68}, 2.3, enamel, true);
    m.caseLayer({0, 0, 3.29}, {17.9, 20.45, .45}, 2.1, cherry);

    // The rear plinth meets the dial face below the receiver hooks.
    m.caseLayer({0, 5.97, 6.79}, {16.85, 7.6, 7.18}, 1.8, enamel, true);
    m.caseLayer({0, 6.13, 10.47}, {16.37, 6.95, .45}, 1.6, cherry);
    m.box(onFace(0, 0, -.83), {15.3, 14.8, 1.66}, cherry, true, -slope);
    for (double x : {-7.65, 7.65}) {
        m.tube(onFace(x, -7.3, -.8), onFace(x, 7.35, -.8), 1.6, cherry);
    }
    // Overlap the rounded side rails without showing through the sloping face.
    for (int i = 0; i < 7; ++i) {
        const double front = -8.5 + 1.87 * i;
        const double top = 3.66 + 1.08 * i;
        m.box({0, (front + 4.2) / 2, (top + 2) / 2}, {16.56 - .02 * i, 4.2 - front, top - 2}, enamel, true);
    }
}

void dial(Phone& m) {
    auto disc = [&](double x, double y, double z, double diameter, double h, unsigned color) {
        m.parts.push_back({onFace(x, y, z), {diameter, diameter, h}, color, 0, 0, -slope, Form::Cylinder, false});
    };
    disc(0, 0, .12, 12.65, .5, wine);
    disc(0, 0, .41, 12.15, .22, brass);
    disc(0, 0, .57, 11.69, .15, ivory);
    disc(0, 0, .74, 9.39, .28, bakelite);
    disc(0, 0, .94, 4.79, .2, brass);
    disc(0, 0, 1.06, 4.38, .14, rubber);
    disc(0, 0, 1.14, 3.94, .12, ivory);
    // Exchange card and a tiny divider line under its brass centre cap.
    m.box(onFace(0, 0, 1.21), {3.16, .92, .04}, brass, false, -slope);
    m.box(onFace(0, 0, 1.24), {3, .76, .04}, ivory, false, -slope);
    m.box(onFace(0, -.12, 1.27), {2.34, .08, .04}, bakelite, false, -slope);
    disc(0, .99, 1.21, .43, .08, brass);

    // Numerals read from the front of the set. One begins at two o'clock.
    constexpr int digits[] = {0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f, 0x3f};
    constexpr Vec3 strokes[] = {{0, .36, 0},   {-.2, .18, 0}, {-.2, -.18, 0}, {0, -.36, 0},
                                {.2, -.18, 0}, {.2, .18, 0},  {0, 0, 0}};
    for (int i = 0; i < 10; ++i) {
        const double a = rad(30. * (i + 1)), x = -std::cos(a), y = std::sin(a);
        disc(x * 3.57, y * 3.57, .89, 1.64, .08, brass);
        disc(x * 3.57, y * 3.57, .94, 1.43, .07, rubber);
        disc(x * 3.57, y * 3.57, .984, 1.14, .05, ivory);
        for (int j = 0; j < 7; ++j) {
            if (digits[i] & (1 << j)) {
                const Vec3 d = strokes[j];
                const Vec3 size = d.x == 0 ? Vec3{.44, .102, .05} : Vec3{.105, .36, .05};
                m.box(onFace(x * 5.25 + d.x, y * 5.25 + d.y, .669), size, bakelite, false, -slope);
            }
        }
    }
    // Stationary finger stop over the rotating plate.
    disc(-5, -2.54, .93, .84, .67, brass);
    m.tube(onFace(-5, -2.54, 1.22), onFace(-3.05, -1.49, 1.22), .46, brass);
    m.tube(onFace(-3.05, -1.49, 1.17), onFace(-3.05, -1.49, 1.82), .44, brass);
}

void handset(Phone& m) {
    constexpr double y = 5.34;
    for (double side : {-1., 1.}) {
        // Twin cradle horns and spring-loaded hook switch.
        const double x = side * 5.53;
        m.box({x, y, 11.53}, {1.55, 5.27, 1.95}, enamel, true);
        m.drum({x, y, 13}, 1.11, 1.58, bakelite);
        for (double dy : {-2.26, 2.26}) {
            m.box({x, y + dy, 13}, {1.54, 1.15, 2.48}, cherry);
            m.oval({x, y + dy, 14.2}, {1.54, 1.16, 1.26}, cherry);
        }

        // Flared, inward-facing mouthpiece and earpiece. Rings follow the cup axis.
        const double tilt = -side * 18;
        const Vec3 head{side * 9.95, y, 12.65};
        const Vec3 axis{-std::sin(rad(tilt)), 0, std::cos(rad(tilt))};
        m.oval(head + axis * .38, {5.77, 5.77, 4.72}, cherry, tilt);
        m.drum(head - axis * .31, 5.81, 1.64, cherry, tilt, true);
        m.drum(head - axis * 1.23, 5.95, .36, wine, tilt);
        m.drum(head - axis * 1.64, 6.06, .62, enamel, tilt);
        m.drum(head - axis * 2.03, 5.58, .24, cherry, tilt);
        m.drum(head - axis * 2.16, 3.78, .16, wine, tilt);
        for (int i = 0; i < 8; ++i) {
            const double a = i * pi / 4;
            const Vec3 offset{1.18 * axis.z * std::cos(a), 1.18 * std::sin(a), -1.18 * axis.x * std::cos(a)};
            m.drum(head - axis * 2.25 + offset, .37, .09, rubber, tilt);
        }
        m.oval({side * 7.3, y, 14.44}, {7.25, 3.78, 2.74}, cherry, -side * 13);
    }
    m.oval({0, y, 15.19}, {19.6, 3.51, 2.67}, cherry);
    m.box({0, y, 14.92}, {12.3, 2.68, 1.82}, cherry, true);
}

void curlyCord(Phone& m) {
    // Wind the rubber cord around a pair of tangent Beziers from handset
    // to shelf and back to the side jack. The cross section follows the bend.
    Vec3 last{12.05, 5.34, 13.0};
    auto wind = [&](Vec3 a, Vec3 b, Vec3 c, Vec3 d, int turns) {
        constexpr int sides = 7;
        for (int i = 0; i <= turns * sides; ++i) {
            const double t = double(i) / (turns * sides), u = 1 - t;
            const Vec3 p = a * (u * u * u) + b * (3 * u * u * t) + c * (3 * u * t * t) + d * (t * t * t);
            const Vec3 v = ((b - a) * (u * u) + (c - b) * (2 * u * t) + (d - c) * (t * t)).unit();
            const Vec3 n = Vec3{-v.y, v.x, 0}.unit(), h{-v.z * n.y, v.z * n.x, v.x * n.y - v.y * n.x};
            const double phase = 2 * pi * i / sides;
            const Vec3 next = p + n * (.39 * std::cos(phase)) + h * (.39 * std::sin(phase));
            if ((next - last).length() > .01) {
                m.tube(last, next, .325, rubber);
            }
            last = next;
        }
    };
    wind({13.3, 5.25, 12.94}, {15.4, 3.5, 12.25}, {11.9, -4.6, .55}, {14.4, -4.6, .55}, 13);
    wind({14.4, -4.6, .55}, {20.2, -4.6, .55}, {19.5, 7.8, .55}, {11.8, 6.35, .81}, 17);
    m.tube(last, {8.8, 6.35, 1.78}, .43, rubber);
}

} // namespace

Shapes rotaryPhoneShapes() {
    Phone phone;
    housing(phone);
    dial(phone);
    handset(phone);
    curlyCord(phone);
    return std::move(phone.parts);
}
} // namespace play
