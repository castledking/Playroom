#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace play {
constexpr double pi = 3.14159265358979323846;
constexpr double rad(double deg) {
    return deg * pi / 180.;
}
constexpr double deg(double radians) {
    return radians * 180. / pi;
}
struct Vec3 {
    double x = 0, y = 0, z = 0;
    constexpr Vec3 operator+(Vec3 v) const { return {x + v.x, y + v.y, z + v.z}; }
    Vec3 operator-(Vec3 v) const { return {x - v.x, y - v.y, z - v.z}; }
    Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
    double dot(Vec3 v) const { return x * v.x + y * v.y + z * v.z; }
    double length() const { return std::sqrt(dot(*this)); }
    Vec3 unit() const { return *this * (1. / std::max(length(), 1e-12)); }
    Vec3 rotated(double yaw) const {
        const double c = std::cos(rad(yaw)), s = std::sin(rad(yaw));
        return {x * c - y * s, x * s + y * c, z};
    }
};
struct Pose {
    Vec3 pos;
    double yaw = 0;
    Vec3 world(Vec3 p) const { return pos + p.rotated(yaw); }
    Vec3 local(Vec3 p) const { return (p - pos).rotated(-yaw); }
};
using Id = int;
} // namespace play
