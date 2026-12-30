#pragma once
#include "Math3.h"
#include <map>
namespace play {
// Centimetres, Unreal axes, sRGB 0xRRGGBB. Cylinder axis is local Z.
enum class Form { Box, Cylinder, Sphere };
struct Shape {
    Vec3 center, size;
    unsigned color;
    double yaw = 0, pitch = 0, roll = 0;
    Form form = Form::Box;
    bool solid = true;
    bool traceOnly = false; // surfaces with analytical movement and clearance tests
    bool roadbed = false;   // reserve headroom for a passing train
    bool shelf = false;     // usable horizontal surface of a built-in ledge
    bool trackProxy = false; // collision geometry replaced by the swept surface for rendering
    bool lampProxy = false; // simpler shade and base for placement and the SDL client
    bool chassis = false; // wheelsets and couplers follow the rails without body roll
};
using Shapes = std::vector<Shape>;
bool overlapsSolid(Pose a, const Shapes& first, Pose b, const Shapes& second);
enum class VehicleRole { None, Engine, Carriage };
struct Item {
    std::string key, label, category;
    Shapes shapes;
    VehicleRole role = VehicleRole::None;
    bool onePerLayout = false;
};
struct Seed {
    std::string key;
    Pose pose;
};
// +X points away from the entrance, +Y to the right. The landing
// removes a rectangle from the front right of the bounding floor plan.
struct RoomOptions {
    double recessDepth = 224, recessWidth = 310;
    double closetWidth = 204, closetDepth = 230, closetHeight = 159;
    double slopeDegrees = 45;
};
struct Room : RoomOptions {
    double depth = 724, width = 840, height = 260;
    static constexpr double ledgeDepth = 32;
    double ledgeHeight() const;
    Vec3 phoneSpot() const { return {(depth + recessDepth) / 2, width - ledgeDepth / 2, ledgeHeight()}; }
    double futonY() const { return .38 * width; }
    Vec3 windowLight() const { return {depth - 84, futonY(), 165}; }
    static constexpr Vec3 deskLamp{51, -11, 75};
    static constexpr Vec3 deskLight = deskLamp + Vec3{0, 8, 30};
    static constexpr double clockX = 94;
    double shortWall() const { return width - recessWidth; }
    double closetX() const { return recessDepth / 2; }
    // The lower flight and the utility alcove share one stair section.
    static constexpr double stairWallX = -10, stairWidth = 104, deckThickness = 19;
    static constexpr int risers = 10;
    static constexpr double stairCenterX() { return stairWallX - stairWidth / 2; }
    static constexpr double stairOutsideX() { return stairWallX - stairWidth; }
    double stairRun() const { return std::min(28., (shortWall() - 136) / (risers - 1)); }
    double stairFoot() const { return shortWall() - (risers - 1) * stairRun(); }
    double stairRise() const { return (closetHeight + deckThickness) / risers; }
    Shape ridge() const {
        constexpr double heightCm = 3 * 2.54, thicknessCm = 1.5 * 2.54;
        return {{stairCenterX(), shortWall(), heightCm / 2}, {stairWidth, thicknessCm, heightCm}, 0x998775};
    }
    double slopeTangent() const { return std::tan(rad(slopeDegrees)); }
    double slopeStart() const { return shortWall() - (height - closetHeight) / slopeTangent(); }
    Vec3 mainLight() const { return {depth * .52, shortWall() * .54, height - 30}; }
    Vec3 closetLight() const { return {closetX(), shortWall() + 56, closetHeight - 29}; }
    Vec3 wingLight() const { return {(depth + recessDepth) / 2, width - recessWidth / 2, height - 30}; }
    Shapes shell;
    std::vector<Seed> objects;
    std::vector<Item> items;
    std::map<std::string, std::string> railLabels;
    Vec3 spawn; // feet
    double spawnYaw = 0;
    Vec3 hinge; // swinging closet door
    double openYaw = 90;
    Shapes door; // relative to hinge, closed at yaw 0
};
Room makeRoom(double depth = 724, double width = 840, double height = 260, RoomOptions options = {});
Shapes rotaryPhoneShapes();
struct RailDef;
Shapes hillShapes(const RailDef& def);
Shapes mountainShapes();
Shapes scaleHeight(Shapes parts, double factor);
Shapes withCargo(Shapes parts, Vec3 seat);
Shapes alpineLodgeShapes();
Shapes alpineHillShapes();
Shapes alpineCarShapes();
Shapes alpineCrateShapes();
Shapes alpineSupports(const RailDef& def);
Shapes grandStationShapes();
Shapes cityCenterShapes();
Shapes expressShapes(bool motor);
Shapes silverShapes(bool motor);
enum class Chassis { Standard, SilverCab, SilverCoach };
Shapes vehicleChassis(Chassis style = Chassis::Standard);
Shapes trackShapes(const std::string& key, int branch, bool raised = false, unsigned pierMask = 3);
const Shapes& rainbowLights();
Shapes vehicleShapes(bool motor);
Shapes supportShapes();
Shapes strutShapes();
Shapes mountainPlatform();
} // namespace play
