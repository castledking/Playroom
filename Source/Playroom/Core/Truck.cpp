#include "Sandbox.h"

namespace play {
bool Sandbox::startDriving(Id id) {
    auto* truck = active(id);
    if (!truck || !cargoTruck(truck->key) || holding()) {
        return false;
    }
    for (const auto& [carId, car] : state.objects) {
        if (car.parent == id) {
            notice("K  uncouple the cars before driving off the rails");
            return false;
        }
    }
    checkpoint();
    clearMarks();
    selected = id;
    watch = driveChase;
    driveSpeed = 0;
    truck->running = false;
    truck->speedBias = truck->roll = 0;
    notice(truck->onFloor() ? "Drive up the low end of a floor ramp to join the track"
                            : "Follow the rails     /     Drive down a floor ramp to leave");
    return true;
}

void Sandbox::driveTruck(double seconds, Motion motion) {
    auto* truck = active(selected);
    if (!truck || !cargoTruck(truck->key)) {
        watch = 0;
        return;
    }
    const double limit = motion.precise ? 12. : (motion.fast ? 68. : 40.);
    const double target = std::clamp(motion.forward, -1., 1.) * limit;
    const double change = (target == 0 || target * driveSpeed < 0 ? 175. : 100.) * seconds;
    driveSpeed += std::clamp(target - driveSpeed, -change, change);
    const double step = driveSpeed * seconds;
    if (!step && (!motion.right || !truck->onFloor())) {
        return;
    }

    Object next = *truck;
    if (truck->onFloor()) {
        const double turn = motion.right * seconds * (motion.precise ? 48. : 116.);
        next.pose.yaw = std::remainder(next.pose.yaw + (step < 0 ? -turn : turn), 360.);
        next.pose.pos = next.pose.world({step, 0, 0});

        // Only the low end captures wheels. Approach forwards or in
        // reverse, preserving which end of the vehicle is leading on the rail.
        if (step) {
            for (const auto& [id, ramp] : state.objects) {
                if (ramp.stored || !floorRamp(ramp.key)) {
                    continue;
                }
                const Vec3 local = ramp.pose.local(next.pose.pos);
                const double heading = std::cos(rad(next.pose.yaw - ramp.pose.yaw));
                if (local.x < floorRampSocket || local.x > floorRampRun || std::abs(local.y) > railWidth / 2 ||
                    std::abs(heading) < .72 || heading * step >= 0) {
                    continue;
                }
                next.at = {id, 0, local.x, heading > 0 ? 1 : -1};
                break;
            }
        }
    } else {
        const Cursor before = next.at;
        if (!graph.advance(next.at, step)) {
            const auto* piece = state.get(next.at.id);
            if (!piece || !floorRamp(piece->key) || step * next.at.facing <= 0) {
                driveSpeed = 0;
                return;
            }
            // The ground end has no port. Carry the remainder of this tick
            // beyond the lip with the same heading and throttle.
            const auto end = graph.sample(next.at);
            const double left = std::abs(step) - (next.at.distance - before.distance);
            next.pose = {end.pos + end.tangent * std::copysign(left, step),
                         deg(std::atan2(end.tangent.y, end.tangent.x))};
            next.pose.pos.z = 0;
            next.at = {};
        }
    }

    if (next.onFloor() ? !truckClear(next) : !proposeVehicle(next, next.at).valid) {
        driveSpeed = 0;
        return;
    }
    if (truck->onFloor() != next.onFloor()) {
        notice(next.onFloor() ? "Floor     /     A D  steer" : "On track     /     T  automatic travel");
    }
    if (step) {
        // Automatic travel resumes in the last driven direction.
        next.speed = std::copysign(std::abs(next.speed), step);
    }
    *truck = next;
}
} // namespace play
