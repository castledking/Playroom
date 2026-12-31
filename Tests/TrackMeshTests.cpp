#include "Shapes.h"
#include "TrackMesh.h"
#include <cstdlib>
#include <iostream>

namespace {
using namespace play;
std::string variant;
void require(bool condition, const char* expression, int line) {
    if (!condition) {
        std::cerr << "TrackMeshTests.cpp:" << line << " (" << variant << "): " << expression << " failed\n";
        std::exit(1);
    }
}
#define EXPECT(...) require((__VA_ARGS__), #__VA_ARGS__, __LINE__)
constexpr double epsilon = 1e-6;
bool close(double a, double b) {
    return std::abs(a - b) < epsilon;
}
Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

void triangles(const TrackMesh& mesh) {
    EXPECT(!mesh.indices.empty() && mesh.indices.size() % 3 == 0);
    for (const auto& v : mesh.vertices) {
        EXPECT(std::isfinite(v.position.length()) && close(v.normal.length(), 1));
    }
    for (auto index : mesh.indices) {
        EXPECT(index < mesh.vertices.size());
    }
    for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        const auto& a = mesh.vertices[mesh.indices[i]];
        const auto& b = mesh.vertices[mesh.indices[i + 1]];
        const auto& c = mesh.vertices[mesh.indices[i + 2]];
        const Vec3 face = cross(b.position - a.position, c.position - a.position);
        EXPECT(face.length() > epsilon);
        EXPECT(face.dot(a.normal + b.normal + c.normal) < 0); // Unreal uses clockwise front faces.
    }
}

// Inspect the actual cap, in the socket's local frame. A second track can
// cross this plane at another level, or have an unrelated outward tangent.
struct Profile {
    double bed, rail;
};
Profile cap(const TrackMesh& mesh, Vec3 centre, Vec3 outward) {
    const Vec3 lateral{-outward.y, outward.x, 0};
    std::vector<double> base, deck, heads;
    for (const auto& v : mesh.vertices) {
        const Vec3 delta = v.position - centre;
        const double y = lateral.dot(delta);
        if (!close(outward.dot(delta), 0) || (v.normal - outward).length() > epsilon ||
            std::abs(y) > railWidth / 2 + epsilon) {
            continue;
        }
        if (close(delta.z, 0)) {
            base.push_back(y);
        } else if (close(delta.z, bedTop)) {
            deck.push_back(y);
        } else if (close(delta.z, railTop)) {
            heads.push_back(y);
        }
    }
    auto unique = [](auto& points) {
        std::sort(points.begin(), points.end());
        points.erase(std::unique(points.begin(), points.end(), close), points.end());
    };
    unique(base);
    unique(deck);
    unique(heads);
    EXPECT(!base.empty() && close(base.front(), -railWidth / 2) && close(base.back(), railWidth / 2));
    // Splitting the cap around the connector adds interior vertices.
    EXPECT(deck.size() >= 2 && close(deck.front(), -deck.back()));
    EXPECT(deck.back() > railGauge / 2 + railHeadWidth / 2 && deck.back() < railWidth / 2); // bevel
    EXPECT(heads.size() == 4);
    EXPECT(close(heads[0] + heads[1], -railGauge) && close(heads[2] + heads[3], railGauge));
    EXPECT(close(heads[1] - heads[0], heads[3] - heads[2]));
    EXPECT(heads[1] - heads[0] > 0 && heads[1] - heads[0] < railHeadWidth);
    return {deck.back() - deck.front(), heads[1] - heads[0]};
}

// Intersect a vertical line with the visible triangles, including undersides.
// A painted notch or a tab made from a single top face must fail the same probes.
void verticalHits(const TrackMesh& mesh, Vec3 point, auto visit) {
    for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        const auto& a = mesh.vertices[mesh.indices[i]];
        const auto u = mesh.vertices[mesh.indices[i + 1]].position - a.position;
        const auto v = mesh.vertices[mesh.indices[i + 2]].position - a.position;
        const auto offset = point - a.position;
        const double area = cross(u, v).z;
        if (std::abs(area) < epsilon) {
            continue;
        }
        const double x = cross(offset, v).z / area, y = cross(u, offset).z / area;
        if (x >= -epsilon && y >= -epsilon && x + y <= 1 + epsilon) {
            visit(x * u.z + y * v.z - offset.z, a);
        }
    }
}

struct Bed {
    int tops = 0, bottoms = 0;
    unsigned color = 0;
    bool solid() const { return tops == 1 && bottoms == 1; }
    bool empty() const { return tops == 0 && bottoms == 0; }
};
Bed bedAt(const TrackMesh& mesh, Vec3 point) {
    Bed bed;
    verticalHits(mesh, point, [&](double dz, const TrackVertex& face) {
        if (std::abs(dz - bedTop) < .25 && face.normal.z > 0) {
            ++bed.tops;
            bed.color = face.color;
        }
        if (std::abs(dz) < .25 && face.normal.z < 0) {
            ++bed.bottoms;
        }
    });
    return bed;
}

void raisedFinishes() {
    // The top tunnel is a straight, not the second arm of the middle crossing.
    // Probe its centre bed away from the rack, ties and the triangle diagonal.
    for (const char* key : {"tower", "metric.tower"}) {
        variant = key;
        const auto tower = trackMesh(rails().at(key), false, 0);
        EXPECT(bedAt(tower, {towerHalfSpan + 1.4, .95, 2 * levelHeight(key)}).solid());
    }

    // Sample the projecting tab. Its colour is unaffected by the points,
    // elevated centre rack, ties or the blue guardrails.
    auto color = [](const std::string& key, bool raised) {
        const auto& def = rails().at(key);
        const auto& port = def.ports.front();
        const auto point = port.pos + Vec3{-1.03, -1.31, 0}.rotated(port.yaw + 180);
        const auto tab = bedAt(trackMesh(def, raised, 0), point);
        EXPECT(tab.solid());
        return tab.color;
    };
    const auto sand = color("long", false), green = color("long", true), gray = color("gray.long", false);
    EXPECT(sand != green && sand != gray && green != gray);
    for (const auto& [key, def] : rails()) {
        if (!key.starts_with("gray.")) {
            continue;
        }
        variant = key;
        EXPECT(color(key, false) == gray && color(key, true) == gray);
        EXPECT(color(railProfile(key), false) == sand && color(railProfile(key), true) == green);
    }
}

// Viewed from above, the low end of a green ramp meets a honey straight.
// In each cutout the visible plastic belongs to the piece across the seam.
void joinedColors() {
    variant = "short to incline";
    const auto honey = trackMesh(rails().at("short"), false, 0);
    const auto green = trackMesh(rails().at("incline"), false, 0);
    const auto honeyTab = bedAt(honey, {shortRun + 1.03, 1.31, 0});
    const auto greenTab = bedAt(green, {-1.03, -1.31, 0});
    EXPECT(honeyTab.solid() && bedAt(green, {1.03, 1.31, 0}).empty());
    EXPECT(greenTab.solid() && bedAt(honey, {shortRun - 1.03, -1.31, 0}).empty());
    EXPECT(honeyTab.color != greenTab.color);
    EXPECT(honeyTab.color == bedAt(honey, {shortRun - 1.03, 1.31, 0}).color);
    EXPECT(greenTab.color == bedAt(green, {1.03, -1.31, 0}).color);
}

// Walk each socket from the outside in. Both gaps must coincide when a
// neighbouring piece faces back at us. Only one side carries the rectangular tab.
void connector(const TrackMesh& mesh, Vec3 centre, Vec3 inward, bool socket, bool guarded) {
    const Vec3 right{-inward.y, inward.x, 0};
    auto probe = [&](double x, double y) { return bedAt(mesh, centre + inward * x + right * y); };
    // Use the socket frame, even on curved and sloped tracks. Exactly one
    // tongue must protrude at a shared switch entrance and none at a buffer.
    for (double depth : {.23, 1.09, 1.91}) {
        for (double lane : {.86, 1.31, 1.74}) {
            const auto tab = probe(-depth, -lane), slot = probe(depth, lane);
            if (socket) {
                EXPECT(tab.solid());
                EXPECT(slot.empty());
            } else {
                EXPECT(tab.empty());
                EXPECT(slot.solid());
            }
            EXPECT(probe(-depth, lane).empty());
        }
    }
    EXPECT(probe(-2.32, -1.31).empty());
    EXPECT(!probe(2.32, 1.31).empty());
    std::vector<double> ends;
    unsigned ink = 0;
    for (const auto& v : mesh.vertices) {
        const Vec3 delta = v.position - centre;
        // Parallel platforms can share the very same end plane.
        if (close(delta.dot(inward), 0) && std::abs(delta.dot(right)) <= railWidth / 2 + epsilon &&
            delta.z > bedTop + epsilon && delta.z < bedTop + .1 &&
            v.normal.z > .99) {
            ends.push_back(delta.dot(right));
            ink = v.color;
        }
    }
    if (!socket) {
        EXPECT(ends.empty()); // No false snap target at the blind end of a buffer.
        return;
    }
    std::sort(ends.begin(), ends.end());
    EXPECT(ends.size() == 6); // Two outside edges, two tab openings, no duplicate on a shared turnout.
    for (int i = 0; i < 3; ++i) {
        EXPECT(close(ends[i], -ends[5 - i]));
    }
    EXPECT(ends[3] > .54 && ends[4] > ends[3] && ends[4] < railGauge / 2 - railHeadWidth / 2);
    EXPECT(ends[4] - ends[3] >= .95);
    EXPECT(ends.back() > railGauge / 2 + railHeadWidth / 2);
    int heads = 0, rails = 0;
    bool nearSide = false, farSide = false, tip = false;
    for (const auto& v : mesh.vertices) {
        if (v.color != ink || v.normal.z < .99) {
            continue;
        }
        const Vec3 delta = v.position - centre;
        const double x = delta.dot(inward), y = delta.dot(right);
        if (x > .85 && x < 2.55 && std::abs(y) > .54 && std::abs(y) < railGauge / 2 - railHeadWidth / 2 &&
            std::abs(delta.z - bedTop) < .2) {
            EXPECT(y > 0);
            if (x < 1.3) {
                nearSide |= std::abs(y - ends[3]) < .06;
                farSide |= std::abs(y - ends[4]) < .06;
            }
            tip |= x > 1.95;
        }
        if (close(x, 0) && std::abs(y) < railWidth) {
            heads += close(delta.z, railTop);
            rails += delta.z > 2 && delta.z < 4;
        }
    }
    EXPECT(nearSide && farSide && tip && heads == 4);
    EXPECT((rails > 0) == guarded);
}

// Posts are box instances. Test both ends against the swept mesh by
// intersecting a vertical line through each post with the actual triangles.
void guardPosts(const RailDef& def, const TrackMesh& mesh, bool raised) {
    const auto& path = def.paths.front();
    const double lateralRun = path.sample(path.length).pos.y - path.sample(0).pos.y;
    const bool straight = close(lateralRun, 0);
    int posts = 0;
    for (const Shape& post : trackShapes(def.key, 0, raised)) {
        // The spiral ramp also carries cylindrical piers and a wide stop block.
        if (post.trackProxy || post.form != Form::Box || post.size.y > 2 || post.size.z < 2) {
            continue;
        }
        ++posts;
        bool apron = false, guard = false;
        verticalHits(mesh, post.center, [&](double dz, const TrackVertex&) {
            if (std::abs(dz) <= post.size.z / 2) {
                apron |= dz < -1;
                guard |= dz > 1;
            }
        });
        EXPECT(apron && guard);
    }
    EXPECT(posts >= (straight ? 4 : 2));
    for (const auto& sample : {path.sample(0), path.sample(path.length)}) {
        const Vec3 side{-sample.tangent.y, sample.tangent.x, 0};
        bool left = false, right = false;
        for (const auto& v : mesh.vertices) {
            const Vec3 delta = v.position - sample.pos;
            if (close(delta.dot(sample.tangent), 0) && delta.z > 2 && delta.z < 4) {
                left |= delta.dot(side) < -railWidth / 2;
                right |= delta.dot(side) > railWidth / 2;
            }
        }
        EXPECT(left == (straight || lateralRun > 0));
        EXPECT(right == (straight || lateralRun < 0));
    }
}

void wheels(bool motor) {
    variant = motor ? "engine" : "carriage";
    int left = 0, right = 0;
    for (const auto& s : vehicleShapes(motor)) {
        if (s.form == Form::Cylinder && close(std::abs(s.roll), 90) && close(s.center.z, s.size.x / 2)) {
            EXPECT(close(std::abs(s.center.y), railGauge / 2));
            EXPECT(s.size.z >= railHeadWidth);
            ++(s.center.y < 0 ? left : right);
        }
    }
    EXPECT(left == 2 && right == 2);
}
} // namespace

int main() {
    // Match the actual running surfaces after chamfering. Nominal width and
    // centre spacing alone would miss a step between two different bevels.
    variant = "reference straight";
    const auto standard = cap(trackMesh(rails().at("short"), false, 0), {}, {-1, 0, 0});
    for (const auto& [key, def] : rails()) {
        for (bool raised : {false, true}) {
            for (int branch = 0; branch < (def.switchPort >= 0 ? switchSettings(key) : 1); ++branch) {
                variant = key + (raised ? " raised" : " base") + (branch ? " branch" : "");
                const auto mesh = trackMesh(def, raised, branch);
                triangles(mesh);
                const bool guarded = isIncline(key) || (raised && hasRaisedVariant(key));
                for (const auto& port : def.ports) {
                    const Vec3 outward = Vec3{1, 0, 0}.rotated(port.yaw);
                    const auto end = cap(mesh, port.pos, outward);
                    EXPECT(close(end.bed, standard.bed) && close(end.rail, standard.rail));
                    connector(mesh, port.pos, outward * -1, port.type != "capped", guarded);
                }
                for (const auto& path : def.paths) {
                    if (floorRamp(key)) {
                        double lip = 0;
                        for (const auto& v : mesh.vertices) {
                            EXPECT(v.position.z >= 0);
                            if (close(v.position.x, floorRampRun)) {
                                lip = std::max(lip, v.position.z);
                            }
                        }
                        EXPECT(close(lip, .04 * railTop));
                    } else if (path.to < 0) {
                        const Sample end = path.sample(path.length);
                        cap(mesh, end.pos + end.tangent * def.bufferLength, end.tangent);
                        connector(mesh, end.pos + end.tangent * def.bufferLength, end.tangent * -1, false, false);
                    }
                }
                if (guarded) {
                    guardPosts(def, mesh, raised);
                }
            }
        }
    }
    joinedColors();
    raisedFinishes();
    wheels(false);
    wheels(true);
    std::cout << "Track mesh tests passed\n";
}
