#include "Renderer.h"
#include "Shaders.h"
#include "ItemIcon.h"
#include "TrackMesh.h"
#if defined(_WIN32)
#include "WinOpenGL.h"
#elif defined(__APPLE__)
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <SDL_opengl.h>
#endif
#include <SDL_ttf.h>
#include <algorithm>
#include <array>
#include <map>
#include <stdexcept>
#include <string>
#include <tuple>

namespace {
using namespace play;
constexpr int resolution = 2048;
GLuint program(const char* vs, const char* fs) {
    GLuint pipeline = glCreateProgram();
    for (auto [type, source] : {std::pair{GL_VERTEX_SHADER, vs}, std::pair{GL_FRAGMENT_SHADER, fs}}) {
        GLuint shader = glCreateShader(type);
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);
        GLint ok;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char message[2048];
            glGetShaderInfoLog(shader, sizeof message, nullptr, message);
            throw std::runtime_error(message);
        }
        glAttachShader(pipeline, shader);
        glDeleteShader(shader);
    }
    glLinkProgram(pipeline);
    GLint ok;
    glGetProgramiv(pipeline, GL_LINK_STATUS, &ok);
    if (!ok) {
        char message[2048];
        glGetProgramInfoLog(pipeline, sizeof message, nullptr, message);
        throw std::runtime_error(message);
    }
    return pipeline;
}

struct Basis {
    Vec3 x, y, z;
    Vec3 apply(Vec3 v) const { return x * v.x + y * v.y + z * v.z; }
};
Basis orientation(double yaw, double pitch, double roll = 0) {
    const double a = std::cos(rad(pitch)), b = std::sin(rad(pitch));
    const double c = std::cos(rad(roll)), d = std::sin(rad(roll));
    return {Vec3{a, 0, b}.rotated(yaw), Vec3{b * d, c, -a * d}.rotated(yaw), Vec3{-b * c, d, a * c}.rotated(yaw)};
}
struct Point {
    float x, y, z;
    Point(Vec3 p) : x(p.x), y(p.y), z(p.z) {}
};
Point rgb(unsigned value) {
    return Vec3{(value >> 16) / 255., ((value >> 8) & 255) / 255., (value & 255) / 255.};
}

struct Vertex {
    Point p, n;
    Point tint = Vec3{1, 1, 1};
};
std::vector<Vertex> mesh(Form form) {
    std::vector<Vertex> out;
    auto quad = [&](Vertex a, Vertex b, Vertex c, Vertex d) { out.insert(out.end(), {a, b, c, a, c, d}); };
    if (form == Form::Box) {
        const Vec3 axes[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        for (int i = 0; i < 3; ++i) {
            for (double s : {-1., 1.}) {
                Vec3 n = axes[i] * s, u = axes[(i + 1) % 3], v = axes[(i + 2) % 3] * s;
                quad({n - u - v, n}, {n + u - v, n}, {n + u + v, n}, {n - u + v, n});
            }
        }
    } else {
        for (int i = 0; i < 24; ++i) {
            Vec3 a = Vec3{1, 0, 0}.rotated(i * 15.), b = a.rotated(15.), top{0, 0, 1}, bottom{0, 0, -1};
            if (form == Form::Cylinder) {
                quad({a + bottom, a}, {b + bottom, b}, {b + top, b}, {a + top, a});
                out.insert(out.end(), {{top, top},
                                       {a + top, top},
                                       {b + top, top},
                                       {bottom, bottom},
                                       {b + bottom, bottom},
                                       {a + bottom, bottom}});
            } else {
                auto at = [&](Vec3 dir, int j) -> Vertex {
                    Vec3 v = dir * std::cos(rad(j * 15.)) + top * std::sin(rad(j * 15.));
                    return {v, v};
                };
                for (int j = -6; j < 6; ++j) {
                    quad(at(a, j), at(b, j), at(b, j + 1), at(a, j + 1));
                }
            }
        }
    }
    return out;
}

std::vector<Vertex> mesh(const RailDef& definition, bool raised, int branch) {
    const auto data = trackMesh(definition, raised, branch);
    std::vector<Vertex> out;
    out.reserve(data.indices.size());
    // Unreal winds its triangles opposite to our OpenGL primitives.
    for (size_t i = 0; i < data.indices.size(); i += 3) {
        for (int corner : {0, 2, 1}) {
            const auto& v = data.vertices[data.indices[i + corner]];
            out.push_back({v.position, v.normal, rgb(v.color)});
        }
    }
    return out;
}

// The collision proxy is a stack of solid drums. A single hollow skin
// lets the bulbs show through without blending overlapping end caps.
std::vector<Vertex> lampShade() {
    std::vector<Vertex> out;
    for (int i = 0; i < 8; ++i) {
        const Vec3 a = Vec3{1, 0, 0}.rotated(45. * i - 22.5), b = a.rotated(45.);
        auto pane = [&](double u, double v) -> Vertex {
            const double angle = .31 + 1.19 * v;
            const Vec3 point = (a * (1 - u) + b * u) * (21 * std::cos(angle)) +
                               Vec3{0, 0, 35.4 + 17.4 * (std::sin(angle) - .305)};
            const Vec3 normal = (a + b).unit() * std::cos(angle) + Vec3{0, 0, std::sin(angle)};
            // Carry width-weighted U in the tint attribute so lines stay
            // continuous across each panel's tapering triangular strips.
            return {point, normal, Vec3{u * std::cos(angle), v, std::cos(angle)}};
        };
        for (int j = 0; j < 12; ++j) {
            const double lo = j / 12., hi = (j + 1) / 12.;
            out.insert(out.end(), {pane(0, lo), pane(1, lo), pane(1, hi), pane(0, lo), pane(1, hi), pane(0, hi)});
        }
    }
    return out;
}

// Share one instance buffer per primitive or unique mould, regardless of
// how many times that track is placed in the room.
struct Instance {
    Point center, x, y, z, color;
    float material;
};
struct Batch {
    std::vector<Instance> items;
    GLuint buffer = 0;
    void upload() {
        if (items.empty()) {
            return;
        }
        if (!buffer) {
            glGenBuffers(1, &buffer);
        }
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glBufferData(GL_ARRAY_BUFFER, items.size() * sizeof(Instance), items.data(), GL_DYNAMIC_DRAW);
    }
    ~Batch() { glDeleteBuffers(1, &buffer); }
};
using Primitives = std::array<Batch, 3>;
void appendLamp(Primitives& group, Batch& shades, Pose desk) {
    const auto basis = orientation(desk.yaw, 0);
    const Vec3 center = desk.world(Room::deskLamp);
    shades.items.push_back({center, basis.x, basis.y, basis.z, Vec3{1, 1, 1}, 0});
    constexpr unsigned bronze = 0x634530, brass = 0xb28445, bulb = 0xffdd92;
    auto solid = [&](Form form, double x, double z, Vec3 radius, unsigned color, bool horizontal = false) {
        const auto axis = horizontal ? orientation(desk.yaw, 90) : basis;
        group[int(form)].items.push_back({center + basis.apply({x, 0, z}), axis.x * radius.x, axis.y * radius.y,
                                          axis.z * radius.z, rgb(color), color == bulb ? -2.f : 0.f});
    };
    solid(Form::Cylinder, 0, 1.5, {10.4, 10.4, 1.5}, bronze);
    solid(Form::Cylinder, 0, 3, {9, 9, .2}, brass);
    solid(Form::Sphere, 0, 3.2, {8, 8, 4}, bronze);
    solid(Form::Cylinder, 0, 26, {1.4, 1.4, 21.5}, bronze);
    solid(Form::Cylinder, 0, 7, {3.2, 3.2, 1.1}, bronze);
    solid(Form::Cylinder, 0, 8.2, {3.1, 3.1, .18}, brass);
    solid(Form::Cylinder, 0, 27, {2.2, 2.2, 1.5}, bronze);
    solid(Form::Cylinder, 0, 28.5, {2.3, 2.3, .16}, brass);
    solid(Form::Cylinder, 0, 47.8, {3, 3, .55}, bronze);
    solid(Form::Cylinder, 0, 48.5, {2, 2, .2}, brass);
    solid(Form::Sphere, 0, 50, {1.1, 1.1, 3}, bronze);
    for (double side : {-1., 1.}) {
        solid(Form::Cylinder, 4.6 * side, 34.15, {.75, .75, 4.6}, bronze, true);
        solid(Form::Cylinder, 7.8 * side, 34.15, {1.8, 1.8, 1.3}, brass, true);
        solid(Form::Sphere, 11.7 * side, 34.15, {3, 1.55, 1.55}, bulb);
        solid(Form::Cylinder, 8 * side, 28, {.12, .12, 6}, brass);
        solid(Form::Sphere, 8 * side, 20, {.72, .72, 2}, brass);
    }
}

void appendShapes(Primitives& group, const Part& part, const Basis& parent, bool hasSurface) {
    for (const auto& s : *part.shapes) {
        if ((hasSurface && s.trackProxy) || (s.lampProxy && part.model == "desk")) {
            continue;
        }
        const Vec3 pos = part.pose.pos + parent.apply(s.center);
        const Basis basis = orientation(s.yaw, s.pitch, s.roll);
        float material = 0;
        if (part.id == 0 && pos.z < 0 && !s.solid) {
            material = 3;
        }
        if (s.color == 0x673f2c || s.color == 0xb27545 || s.color == 0x92532f) {
            material = 1;
        }
        if (part.id == 0 && (s.traceOnly || pos.z > 200 || s.size.z > 107)) {
            material = -1; // roof and partitions
        }
        if (part.id == -3 || s.color == 0xc9edf1 || s.color == 0xffdd92 || s.color == 0xfff1cd) {
            material = -2; // light sources and snap markers do not cast shadows
        }
        group[int(s.form)].items.push_back({pos, parent.apply(basis.x) * (s.size.x * .5),
                                            parent.apply(basis.y) * (s.size.y * .5),
                                            parent.apply(basis.z) * (s.size.z * .5), rgb(s.color), material});
    }
}
void attribute(int index, int count, size_t stride, size_t start, bool instanced = false) {
    glEnableVertexAttribArray(index);
    glVertexAttribPointer(index, count, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(start));
    glVertexAttribDivisor(index, instanced);
}
struct Mesh {
    GLuint vao = 0, vertices = 0;
    GLsizei count = 0;
    void init(const std::vector<Vertex>& data) {
        count = data.size();
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glGenBuffers(1, &vertices);
        glBindBuffer(GL_ARRAY_BUFFER, vertices);
        glBufferData(GL_ARRAY_BUFFER, sizeof(Vertex) * count, data.data(), GL_STATIC_DRAW);
        attribute(0, 3, sizeof(Vertex), 0);
        attribute(1, 3, sizeof(Vertex), sizeof(Point));
        attribute(7, 3, sizeof(Vertex), 2 * sizeof(Point));
    }
    void draw(const Batch& batch) const {
        if (batch.items.empty()) {
            return;
        }
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, batch.buffer);
        for (int i = 0; i < 5; ++i) {
            attribute(i + 2, i == 4 ? 4 : 3, sizeof(Instance), i * sizeof(Point), true);
        }
        glDrawArraysInstanced(GL_TRIANGLES, 0, count, batch.items.size());
    }
    ~Mesh() {
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vertices);
    }
};

using TrackCache = std::map<std::tuple<std::string, bool, int>, Mesh>;

struct Group {
    Primitives primitives;
    std::map<const Mesh*, Batch> tracks;
    void clear() {
        for (auto& batch : primitives) {
            batch.items.clear();
        }
        for (auto& [surface, batch] : tracks) {
            batch.items.clear();
        }
    }
    void append(const Part& part, TrackCache& cache) {
        const Basis parent = orientation(part.pose.yaw, part.pitch);
        bool hasSurface = false;
        if (part.rail) {
            const bool raised = part.pose.pos.z >= railRise - .001;
            auto [it, inserted] = cache.try_emplace(std::make_tuple(part.rail->key, raised, part.branch));
            auto& surface = it->second;
            if (inserted) {
                surface.init(mesh(*part.rail, raised, part.branch));
            }
            hasSurface = surface.count > 0;
            if (hasSurface) {
                tracks[&surface].items.push_back({part.pose.pos, parent.x, parent.y, parent.z, Vec3{1, 1, 1}, 0});
            }
        }
        if (part.shapes) {
            appendShapes(primitives, part, parent, hasSurface);
        }
    }
    void upload() {
        for (auto& batch : primitives) {
            batch.upload();
        }
        for (auto& [surface, batch] : tracks) {
            batch.upload();
        }
    }
    void draw(const Mesh* meshes, GLint shape = -1) const {
        for (int i = 0; i < 3; ++i) {
            if (shape >= 0) {
                glUniform1i(shape, i);
            }
            meshes[i].draw(primitives[i]);
        }
        if (!tracks.empty() && shape >= 0) {
            glUniform1i(shape, 3); // Use the mould's actual normals, without the box edge treatment.
        }
        for (const auto& [surface, batch] : tracks) {
            surface->draw(batch);
        }
    }
};

struct Label {
    GLuint texture;
    int w, h;
};
TTF_Font* openFace(int size, bool bold) {
#if defined(_WIN32)
    const char* windows = SDL_getenv("WINDIR");
    const std::string dir = std::string(windows ? windows : "C:/Windows") + "/Fonts/";
    const std::string paths[] = {dir + (bold ? "segoeuib.ttf" : "segoeui.ttf"),
                                 dir + (bold ? "arialbd.ttf" : "arial.ttf"), dir + "segoeui.ttf"};
#elif defined(__APPLE__)
    const std::string paths[] = {bold ? "/System/Library/Fonts/Supplemental/Arial Bold.ttf"
                                      : "/System/Library/Fonts/Supplemental/Arial.ttf",
                                 "/System/Library/Fonts/Helvetica.ttc", "/System/Library/Fonts/HelveticaNeue.ttc"};
#else
    const std::string paths[] = {"/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
                                 "/usr/share/fonts/liberation/LiberationSans-Regular.ttf",
                                 "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                                 "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf"};
#endif
    for (const auto& path : paths) {
        if (auto* font = TTF_OpenFont(path.c_str(), size)) {
            if (bold) {
                TTF_SetFontStyle(font, TTF_STYLE_BOLD);
            }
            return font;
        }
    }
    throw std::runtime_error(std::string("Cannot open a system UI font: ") + TTF_GetError());
}
struct FontCache {
    std::map<std::pair<int, bool>, TTF_Font*> fonts;
    std::map<std::tuple<int, int, bool, std::string>, Label> labels;
    void clear() {
        for (const auto& [key, label] : labels) {
            glDeleteTextures(1, &label.texture);
        }
        labels.clear();
    }
    TTF_Font* face(int size, bool bold) {
        auto& font = fonts[{size, bold}];
        if (!font) {
            font = openFace(size, bold);
        }
        return font;
    }
    Label get(const std::string& text, int width, int height, bool bold) {
        if (labels.size() > 320) {
            clear();
        }
        auto key = std::make_tuple(width, height, bold, text);
        if (auto it = labels.find(key); it != labels.end()) {
            return it->second;
        }
        // Fit by changing the rasterized font size. Draw the final texture 1:1.
        int size = std::max(1, int(std::round(.78 * height)));
        auto* font = face(size, bold);
        while (size > 1) {
            int w, h;
            if (TTF_SizeUTF8(font, text.c_str(), &w, &h) != 0) {
                throw std::runtime_error(TTF_GetError());
            }
            if (w <= width && h <= height) {
                break;
            }
            const double ratio = std::min(double(width) / std::max(w, 1), double(height) / std::max(h, 1));
            size = std::clamp(int(size * ratio), 1, size - 1);
            font = face(size, bold);
        }
        auto* surface = TTF_RenderUTF8_Blended(font, text.c_str(), {255, 255, 255, 255});
        if (!surface) {
            throw std::runtime_error(TTF_GetError());
        }
        Label label{0, surface->w, surface->h};
        glGenTextures(1, &label.texture);
        glBindTexture(GL_TEXTURE_2D, label.texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, surface->pitch / 4);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, label.w, label.h, 0, GL_BGRA, GL_UNSIGNED_BYTE, surface->pixels);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        SDL_FreeSurface(surface);
        labels.emplace(std::move(key), label);
        return label;
    }
    ~FontCache() {
        clear();
        for (const auto& [size, font] : fonts) {
            TTF_CloseFont(font);
        }
    }
};
} // namespace

struct Renderer::Impl {
    Mesh meshes[3];
    Mesh shade;
    Batch shades;
    TrackCache trackCache;
    Group stationary, moving, ghost;
    unsigned revision = ~0u;
    bool valid = true;
    Vec3 deskLight;
    FontCache text;
    std::map<std::string, GLuint> icons;
    GLuint scene = program(shaders::scene, shaders::lighting);
    GLuint depth = program(shaders::scene, shaders::depth);
    GLuint hud = program(shaders::hud, shaders::ink);
    GLuint map, fbo, quad;
    explicit Impl(const Room& room) {
        // Both passes must use the same world bounds for the sun's shadow map.
        auto dimensions = [&](GLuint pipeline) {
            glUseProgram(pipeline);
            glUniform3f(glGetUniformLocation(pipeline, "roomSize"), room.depth, room.width, room.height);
        };
        dimensions(depth);
        dimensions(scene);
        glUniform2f(glGetUniformLocation(scene, "corner"), room.recessDepth, room.shortWall());
        auto light = [&](const char* name, Vec3 pos) {
            glUniform3f(glGetUniformLocation(scene, name), pos.x, pos.y, pos.z);
        };
        light("windowLight", room.windowLight());
        light("mainLight", room.mainLight());
        light("wingLight", room.wingLight());
        light("closetLight", room.closetLight());
        for (int i = 0; i < 3; ++i) {
            meshes[i].init(mesh(Form(i)));
        }
        shade.init(lampShade());
        glGenVertexArrays(1, &quad);
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glGenTextures(1, &map);
        glBindTexture(GL_TEXTURE_2D, map);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, resolution, resolution, 0, GL_DEPTH_COMPONENT,
                     GL_UNSIGNED_INT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, map, 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            throw std::runtime_error("OpenGL depth buffer unavailable");
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    ~Impl() {
        for (const auto& [key, texture] : icons) {
            glDeleteTextures(1, &texture);
        }
        glDeleteTextures(1, &map);
        glDeleteFramebuffers(1, &fbo);
        glDeleteVertexArrays(1, &quad);
        for (auto pipeline : {scene, depth, hud}) {
            glDeleteProgram(pipeline);
        }
    }
    GLuint thumbnail(const Item& item) {
        auto& texture = icons[item.key];
        if (!texture) {
            const auto icon = renderItemIcon(item.key, item.shapes, 256);
            glGenTextures(1, &texture);
            glBindTexture(GL_TEXTURE_2D, texture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, icon.size, icon.size, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                         icon.rgba.data());
            glGenerateMipmap(GL_TEXTURE_2D);
        }
        return texture;
    }
    void prepare(const Frame& frame) {
        const bool dirty = frame.revision != revision;
        moving.clear();
        ghost.clear();
        if (dirty) {
            stationary.clear();
            shades.items.clear();
            deskLight = {0, 0, -10000};
        }
        for (const auto& part : frame.parts) {
            if (part.id == -2) {
                valid = part.valid;
                ghost.append(part, trackCache);
            } else if (part.moving || part.id < 0) {
                moving.append(part, trackCache);
            } else if (dirty) {
                if (part.model == "desk") {
                    deskLight = part.pose.world(Room::deskLight);
                    appendLamp(stationary.primitives, shades, part.pose);
                }
                stationary.append(part, trackCache);
            }
        }
        if (dirty) {
            stationary.upload();
            shades.upload();
        }
        moving.upload();
        ghost.upload();
        revision = frame.revision;
    }
    void world(const Camera& camera, int w, int h) {
        glEnable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, resolution, resolution);
        glClear(GL_DEPTH_BUFFER_BIT);
        glUseProgram(depth);
        glUniform1i(glGetUniformLocation(depth, "depthOnly"), 1);
        stationary.draw(meshes);
        moving.draw(meshes);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, w, h);
        glClearColor(.77f, .81f, .83f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_CULL_FACE);
        glFrontFace(GL_CW);
        glUseProgram(scene);
        glBindTexture(GL_TEXTURE_2D, map);
        const auto view = orientation(camera.yaw, camera.pitch);
        const Point columns[] = {view.x, view.y, view.z};
        const float focal = 1. / std::tan(rad(camera.fov * .5));
        glUniformMatrix3fv(glGetUniformLocation(scene, "view"), 1, false, &columns[0].x);
        glUniform3f(glGetUniformLocation(scene, "deskLight"), deskLight.x, deskLight.y, deskLight.z);
        glUniform3f(glGetUniformLocation(scene, "eye"), camera.pos.x, camera.pos.y, camera.pos.z);
        glUniform2f(glGetUniformLocation(scene, "focal"), focal, focal * w / h);
        auto shape = glGetUniformLocation(scene, "shape");
        auto preview = glGetUniformLocation(scene, "preview");
        glUniform4f(preview, 0, 0, 0, 0);
        stationary.draw(meshes, shape);
        moving.draw(meshes, shape);
        glEnable(GL_BLEND);
        if (!shades.items.empty()) {
            // Convex, open-bottom shades. Blend the far panes before the near ones.
            glUniform1i(shape, 4);
            glCullFace(GL_FRONT);
            shade.draw(shades);
            glCullFace(GL_BACK);
            shade.draw(shades);
        }
        glUniform4f(preview, valid ? .14f : 1.f, valid ? .96f : .22f, valid ? .77f : .17f, .64f);
        ghost.draw(meshes, shape);
    }
    void overlay(const std::vector<Ink>& items, int w, int h) {
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glBindVertexArray(quad);
        glUseProgram(hud);
        const double scale = hudScale(w, h);
        glUniform2f(glGetUniformLocation(hud, "scale"), 2.f / w, -2.f / h);
        const auto rect = glGetUniformLocation(hud, "rect"), tint = glGetUniformLocation(hud, "tint");
        const auto isLabel = glGetUniformLocation(hud, "isLabel"), isIcon = glGetUniformLocation(hud, "isIcon");
        const auto radius = glGetUniformLocation(hud, "radius");
        glBindTexture(GL_TEXTURE_2D, 0);
        for (const auto& ink : items) {
            const Point c = rgb(ink.color);
            glUniform4f(tint, c.x, c.y, c.z, ink.opacity);
            glUniform1i(isLabel, !ink.text.empty());
            glUniform1i(isIcon, ink.icon != nullptr);
            glUniform1f(radius, ink.radius * scale);
            int x = int(std::round(ink.x * scale)), y = int(std::round(ink.y * scale));
            int width = std::max(1, int(std::round((ink.x + ink.w) * scale)) - x);
            int height = std::max(1, int(std::round((ink.y + ink.h) * scale)) - y);
            if (ink.icon) {
                glBindTexture(GL_TEXTURE_2D, thumbnail(*ink.icon));
            } else if (!ink.text.empty()) {
                auto label = text.get(ink.text, width, height, ink.bold);
                glBindTexture(GL_TEXTURE_2D, label.texture);
                if (ink.align == TextAlign::Center) {
                    x += (width - label.w) / 2;
                } else if (ink.align == TextAlign::Right) {
                    x += width - label.w;
                }
                y += (height - label.h) / 2;
                width = label.w;
                height = label.h;
            }
            glUniform4f(rect, x, y, width, height);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        }
    }
};

Renderer::Renderer(const Room& room) {
#if defined(_WIN32)
    loadOpenGL();
#endif
    impl = std::make_unique<Impl>(room);
}
Renderer::~Renderer() = default;
void Renderer::verifyFonts() {
    // Run this check without a window or GL context on hosted builders.
    for (bool bold : {false, true}) {
        std::unique_ptr<TTF_Font, decltype(&TTF_CloseFont)> font(openFace(20, bold), TTF_CloseFont);
        auto* label = TTF_RenderUTF8_Blended(font.get(), "Playroom", {255, 255, 255, 255});
        if (!label) {
            throw std::runtime_error(TTF_GetError());
        }
        SDL_FreeSurface(label);
    }
}
void Renderer::draw(const Frame& frame, int width, int height) {
    impl->prepare(frame);
    impl->world(frame.camera, width, height);
    impl->overlay(frame.hud, width, height);
}
