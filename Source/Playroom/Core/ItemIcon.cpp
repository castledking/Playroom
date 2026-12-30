#include "ItemIcon.h"
#include "TrackMesh.h"
#include <array>
#include <limits>

namespace play {
namespace {
struct View {
    double azimuth, elevation;
};

// Show the working face of each toy. The two hands of a switch or climb
// share the same view, with the entrance closest to the player.
View viewFor(const std::string& key) {
    if (cityLandmark(key)) {
        return {152, 17};
    }
    if (key == "left" || key == "right" || key.starts_with("fork.") || key.starts_with("parallel.")) {
        return {180, 66};
    }
    if (key == "incline.left" || key == "incline.right") {
        return {180, 38};
    }
    if (plainCurve(key) || key == "crossing" || key == "crossing.compact") {
        return {161, 58};
    }
    if (key == "long" || key == "short" || key == "half" || key == "stop") {
        return {132, 48};
    }
    if (key == "incline.mountain") {
        return {-19, 58};
    }
    if (alpineLodge(key) || key == "alpine.hill") {
        return {-126, 18};
    }
    if (alpineCurl(key)) {
        return {-137, 45};
    }
    if (isTower(key) || key == "mountain" || key == "mountain.base") {
        return {125, 14};
    }
    if (key == "station" || key == "chair" || key == "phone") {
        return {-112, 26};
    }
    if (isStrut(key) || tunnelHill(key) || key == "tv" || key == "futon" || key == "crate") {
        return {153, 24};
    }
    if (builtInVehicle(key)) {
        return {-59, 19};
    }
    if (key == "bear") {
        return {104, 12};
    }
    if (isBridge(key)) {
        return {114, 20};
    }
    return {117, 30};
}

constexpr unsigned sides = 24;
constexpr int sphereSteps = 12;
// Add the same box, cylinder and ellipsoid shapes as the game to the
// track surface. This also covers custom item recipes without authored art.
void appendShape(TrackMesh& mesh, const Shape& s) {
    const Vec3 r = s.size * .5;
    if (s.traceOnly || s.trackProxy || !(r.x > 0 && r.y > 0 && r.z > 0)) {
        return;
    }
    const double cp = std::cos(rad(s.pitch)), sp = std::sin(rad(s.pitch));
    const double cr = std::cos(rad(s.roll)), sr = std::sin(rad(s.roll));
    const Vec3 x = Vec3{cp, 0, sp}.rotated(s.yaw);
    const Vec3 y = Vec3{sp * sr, cr, -cp * sr}.rotated(s.yaw);
    const Vec3 z = Vec3{-sp * cr, sr, cp * cr}.rotated(s.yaw);
    auto vertex = [&](Vec3 p, Vec3 n) {
        const Vec3 world = s.center + x * (p.x * r.x) + y * (p.y * r.y) + z * (p.z * r.z);
        const Vec3 normal = (x * (n.x / r.x) + y * (n.y / r.y) + z * (n.z / r.z)).unit();
        mesh.vertices.push_back({world, normal, s.color});
    };
    auto quad = [&](unsigned a, unsigned b, unsigned c, unsigned d) {
        mesh.indices.insert(mesh.indices.end(), {a, b, c, a, c, d});
    };
    if (s.form == Form::Box) {
        constexpr Vec3 axes[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        for (int i = 0; i < 3; ++i) {
            for (double side : {-1., 1.}) {
                const auto first = unsigned(mesh.vertices.size());
                const Vec3 n = axes[i] * side, a = axes[(i + 1) % 3] * side, b = axes[(i + 2) % 3];
                vertex(n - a - b, n);
                vertex(n + a - b, n);
                vertex(n + a + b, n);
                vertex(n - a + b, n);
                quad(first, first + 1, first + 2, first + 3);
            }
        }
        return;
    }
    static const auto circle = [] {
        std::array<Vec3, sides> points;
        for (unsigned i = 0; i < sides; ++i) {
            points[i] = Vec3{1, 0, 0}.rotated(i * 360. / sides);
        }
        return points;
    }();
    const bool round = s.form == Form::Sphere;
    const int steps = round ? sphereSteps : 1;
    for (int ring = 0; ring <= steps; ++ring) {
        const double angle = pi * (double(ring) / steps - .5);
        const double radius = round ? std::cos(angle) : 1.;
        const Vec3 h{0, 0, std::sin(angle)};
        const auto first = unsigned(mesh.vertices.size());
        for (unsigned i = 0; i < sides; ++i) {
            const Vec3 v = h + circle[i] * radius;
            vertex(v, round ? v : circle[i]);
            if (ring) {
                const auto a = first + i, b = first + (i + 1) % sides;
                quad(a - sides, b - sides, b, a);
            }
        }
    }
    if (!round) {
        for (double side : {-1., 1.}) {
            const auto first = unsigned(mesh.vertices.size());
            const Vec3 n{0, 0, side};
            for (unsigned i = 0; i < sides; ++i) {
                vertex(n + circle[i], n);
                if (i >= 2) {
                    const unsigned a = first + i, b = first + i - 1;
                    mesh.indices.insert(mesh.indices.end(), {first, side > 0 ? b : a, side > 0 ? a : b});
                }
            }
        }
    }
}

struct Vertex {
    Vec3 point, rgb;
};

// A broad window on the upper left and a narrower soft highlight.
Vec3 shade(const Vec3& n, unsigned tint) {
    const double diffuse = std::max(0., n.dot({-.53, -.71, .46}));
    double highlight = std::max(0., n.dot({-.31, -.415, .855}));
    highlight *= highlight;
    highlight *= highlight;
    highlight *= highlight;
    const Vec3 base{double((tint >> 16) & 255), double((tint >> 8) & 255), double(tint & 255)};
    return base * (.57 + .48 * diffuse + .15 * n.z) + Vec3{1, .96, .89} * (44 * highlight * highlight);
}

struct Pixel {
    static constexpr float empty = std::numeric_limits<float>::lowest();
    float depth = empty;
    uint8_t r = 0, g = 0, b = 0;
};

struct Raster {
    int width;
    std::vector<Pixel> pixels;
    explicit Raster(int side) : width(side), pixels(side * side) {}

    void triangle(const Vertex& a, const Vertex& b, const Vertex& c) {
        const Vec3 p = a.point, q = b.point, r = c.point;
        const Vec3 u = q - p, v = r - p;
        const double area = u.x * v.y - u.y * v.x;
        if (area < 1e-7) {
            return;
        }
        const int x0 = int(std::ceil(std::min({p.x, q.x, r.x}))), x1 = int(std::max({p.x, q.x, r.x}));
        const int y0 = int(std::ceil(std::min({p.y, q.y, r.y}))), y1 = int(std::max({p.y, q.y, r.y}));
        const Vec3 cu = b.rgb - a.rgb, cv = c.rgb - a.rgb;
        const double dx = v.y / area, dy = -u.y / area;
        for (int y = y0; y <= y1; ++y) {
            double s = ((x0 - p.x) * v.y - (y - p.y) * v.x) / area;
            double t = ((y - p.y) * u.x - (x0 - p.x) * u.y) / area;
            for (int x = x0; x <= x1; ++x, s += dx, t += dy) {
                if (s < -1e-7 || t < -1e-7 || s + t > 1.0000001) {
                    continue;
                }
                const float depth = float(p.z + s * u.z + t * v.z);
                auto& target = pixels[y * width + x];
                if (depth > target.depth) {
                    const Vec3 color = a.rgb + cu * s + cv * t;
                    auto byte = [](double k) { return uint8_t(std::clamp(k, 0., 255.)); };
                    target = {depth, byte(color.x), byte(color.y), byte(color.z)};
                }
            }
        }
    }

    // Short contact shadows under eaves and rails, plus a darker far edge.
    float shadow(int index) const {
        const int reach = 1 + width / 170;
        if (index < (width + 1) * reach || index + width + 1 >= width * width) {
            return 1;
        }
        const float depth = pixels[index].depth;
        float intensity = 1;
        for (int d : {1, width, width + 1}) {
            intensity -= .065f * (pixels[index - d * reach].depth > depth + 1.1f * reach);
            intensity -= .045f * (pixels[index - d].depth > depth + 1.1f);
            intensity -= .055f * (pixels[index + d].depth < depth - 1.4f);
        }
        return intensity;
    }

    ItemIcon resolve() const {
        const int size = width / 2;
        ItemIcon result{size, std::vector<uint8_t>(size * size * 4)};
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                int coverage = 0;
                Vec3 rgb;
                for (int i : {0, 1, width, width + 1}) {
                    const int index = 2 * (y * width + x) + i;
                    const auto& p = pixels[index];
                    if (p.depth == Pixel::empty) {
                        continue;
                    }
                    ++coverage;
                    rgb = rgb + Vec3{double(p.r), double(p.g), double(p.b)} * shadow(index);
                }
                if (coverage) {
                    auto* rgba = result.rgba.data() + 4 * (y * size + x);
                    rgba[0] = uint8_t(rgb.x / coverage);
                    rgba[1] = uint8_t(rgb.y / coverage);
                    rgba[2] = uint8_t(rgb.z / coverage);
                    rgba[3] = uint8_t((255 * coverage + 2) / 4);
                }
            }
        }
        return result;
    }
};
} // namespace

ItemIcon renderItemIcon(const std::string& key, const Shapes& shapes, int size) {
    if (size < 1 || size > 512) {
        return {};
    }
    const auto rail = rails().find(key);
    TrackMesh mesh;
    if (rail != rails().end()) {
        mesh = trackMesh(rail->second, isBridge(key), 0);
        // The track mesh uses Unreal's opposite front-face winding.
        for (size_t i = 0; i < mesh.indices.size(); i += 3) {
            std::swap(mesh.indices[i], mesh.indices[i + 1]);
        }
    }
    auto append = [&](const Shapes& parts) {
        size_t vertexCount = mesh.vertices.size(), indexCount = mesh.indices.size();
        for (const Shape& s : parts) {
            if (!s.traceOnly && !s.trackProxy) {
                vertexCount += s.form == Form::Box ? 24 : sides * (s.form == Form::Cylinder ? 4 : sphereSteps + 1);
                indexCount += s.form == Form::Box ? 36 : 6 * sides * (s.form == Form::Cylinder ? 2 : sphereSteps);
            }
        }
        mesh.vertices.reserve(vertexCount);
        mesh.indices.reserve(indexCount);
        for (const Shape& s : parts) {
            appendShape(mesh, s);
        }
    };
    if (isBridge(key)) {
        append(trackShapes(key, 0, true));
        if (mouldKey(key) == "bridge.rainbow") {
            append(rainbowLights());
        }
    } else {
        append(shapes);
    }

    const auto view = viewFor(railProfile(key));
    const Vec3 across = Vec3{0, -1, 0}.rotated(view.azimuth);
    const double c = std::cos(rad(view.elevation)), s = std::sin(rad(view.elevation));
    const Vec3 down = Vec3{s, 0, -c}.rotated(view.azimuth);
    const Vec3 front = Vec3{c, 0, s}.rotated(view.azimuth);
    auto project = [&](Vec3 p) { return Vec3{p.dot(across), p.dot(down), p.dot(front)}; };
    Raster raster(size * 2);
    std::vector<Vertex> vertices;
    vertices.reserve(mesh.vertices.size());
    constexpr double limit = 1e8;
    double left = limit, top = limit, right = -limit, bottom = -limit;
    for (const auto& v : mesh.vertices) {
        const auto p = project(v.position);
        // Protect conversion to pixel coordinates from malformed custom shapes.
        if (!(std::abs(p.x) < limit && std::abs(p.y) < limit && std::abs(p.z) < limit)) {
            return {};
        }
        left = std::min(left, p.x);
        right = std::max(right, p.x);
        top = std::min(top, p.y);
        bottom = std::max(bottom, p.y);
        vertices.push_back({p, shade(project(v.normal), v.color)});
    }
    // Fit every vertex inside the padded square before sampling at 2x.
    const Vec3 center{(right + left) / 2, (bottom + top) / 2, 0};
    const double scale = .93 * (raster.width - 1) / std::max({right - left, bottom - top, 1e-6});
    const Vec3 origin{size - .5, size - .5, 0};
    for (auto& v : vertices) {
        v.point = origin + (v.point - center) * scale;
        v.rgb = v.rgb * (1.08 - .2 * v.point.y / raster.width);
    }
    for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        raster.triangle(vertices[mesh.indices[i]], vertices[mesh.indices[i + 1]], vertices[mesh.indices[i + 2]]);
    }
    return raster.resolve();
}
} // namespace play
