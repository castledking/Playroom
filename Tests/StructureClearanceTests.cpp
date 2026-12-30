#include "Rail.h"

#include <cstdlib>
#include <iostream>

namespace {
using namespace play;

// A placement must work in either build order, including away from grid axes.
void check(const std::string& key, const Pose& other, bool valid, int links = 0) {
    for (double angle : {0., 31., 90.}) {
        const Pose base{{145, 192, railRise}, angle};
        Piece first{1, key, base};
        Piece second{2, "long", {base.world(other.pos), angle + other.yaw}};
        for (int order = 0; order < 2; ++order) {
            Graph graph;
            graph.build({first});
            const auto result = graph.snap(second, 0);
            if (result.valid != valid || (valid && result.connections != links)) {
                std::cerr << "Unexpected fit against " << key << " at local " << other.pos.x << ", " << other.pos.y
                          << ", " << other.pos.z << " yaw " << other.yaw << " rotated by " << angle << " (order "
                          << order << ")\n";
                std::exit(1);
            }
            std::swap(first, second);
        }
    }
}
} // namespace

int main() {
    for (const auto* key : {"station", "bridge", "bridge.red", "bridge.blue", "bridge.rainbow"}) {
        check(key, {{-longRun, 0, 0}, 0}, true, 1);
        check(key, {{longRun, 0, 0}, 0}, true, 1);
        check(key, {{shortRun, -shortRun, -railRise}, 90}, true);
        check(key, {{shortRun, -shortRun, 2 * railRise}, 90}, true);
    }

    // The platform is on the positive Y side only. A bed can touch its outside edge.
    check("station", {{0, 10, 0}, 0}, false);
    check("station", {{0, -railWidth, 0}, 0}, true);
    check("station", {{0, 20, 0}, 0}, true);
    check("station", {{shortRun, -shortRun, railRise}, 90}, false);

    for (double side : {-1., 1.}) {
        check("bridge", {{0, side * 9, 0}, 0}, false);
        check("bridge", {{0, side * 10, 0}, 0}, true);
        // The truss tops are lower than a single course.
        check("bridge", {{shortRun, -shortRun, railRise}, 90}, true);
        for (const auto* key : {"bridge.red", "bridge.blue", "bridge.rainbow"}) {
            check(key, {{0, side * 10, 0}, 0}, false);
            check(key, {{0, side * 11, 0}, 0}, true);
        }
    }
    for (const auto* key : {"bridge.red", "bridge.blue", "bridge.rainbow"}) {
        for (double x : {suspensionInset, shortRun, longRun - suspensionInset}) {
            check(key, {{x, -shortRun, railRise}, 90}, false);
            check(key, {{x, -shortRun, -railRise}, 90}, true); // Piers are optional scenery.
        }
        check(key, {{shortRun, -shortRun, 18.5}, 90}, true);
        // Only the illuminated span has a lintel over the running line.
        check(key, {{0, 0, railRise}, 0}, std::string(key) != "bridge.rainbow");
    }
    std::cout << "Station and bridge clearances passed.\n";
}
