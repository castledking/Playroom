#pragma once
#include "Shapes.h"

namespace play {
struct Part {
    static constexpr Id lightOverlay = -4; // unshadowed bulbs on an active toy, separate from its static shell
    Id id = 0; // 0=shell, -1=door, -2=preview, -3=selection or snap guide
    Pose pose;
    const Shapes* shapes = nullptr;
    double pitch = 0;
    bool valid = true; // preview tint
    bool moving = false;
    const RailDef* rail = nullptr;
    int branch = 0;
    std::string model{}; // optional authored mesh with the same origin and scale
    double roll = 0; // degrees of body lean, positive toward the vehicle's right
    bool greenRamp = false; // Ground-level entry matching its connected incline.
};
struct Camera {
    Vec3 pos;
    double yaw = 0, pitch = 0; // degrees
    double fov = 86;           // horizontal
    double roll = 0;            // cab view only
    Vec3 forward() const { return Vec3{std::cos(rad(pitch)), 0, std::sin(rad(pitch))}.rotated(yaw); }
};
// UI coordinates are in logical pixels at a reference height of 900.
// Use a minimum logical width on narrow windows. Text uses a bounded
// line box. Item icons borrow the same immutable catalogue as the scene.
inline double hudScale(double width, double height) {
    return std::min(width / 1000., height / 900.);
}
enum class TextAlign { Left, Center, Right };
struct Ink {
    double x, y, w, h;
    unsigned color;
    double opacity;
    std::string text;
    double radius = 0;
    bool bold = false;
    TextAlign align = TextAlign::Left;
    const Item* icon = nullptr;
};
enum class UiAction { Choose, Close, Clear, Previous, Next, Category, ToggleMetricSupports };
struct HitRegion {
    double x, y, w, h;
    UiAction action;
    int index = 0;
};
struct Frame {
    Camera camera;
    std::vector<Part> parts;
    std::vector<Ink> hud;
    std::vector<HitRegion> controls;
    // Reused by Sandbox::updateFrame. Guides, lit bridges and ghosts follow
    // the placed parts and can change independently on every draw.
    size_t placedCount = 0;
    std::vector<size_t> vehicles;
    unsigned revision = 0; // increments when static room/track/furniture change
};
struct Motion {
    double forward = 0, right = 0, up = 0;
    bool fast = false, precise = false;
};
} // namespace play
