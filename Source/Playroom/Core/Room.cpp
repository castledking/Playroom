#include "Shapes.h"
#include "Rail.h"
#include <utility>

// All dimensions are centimetres. Movable models use floor / bottom centre
// origins. Only load-bearing volumes block movement. Trim, knobs and props
// stay attached to their owner when it is moved or put back in the catalogue.
namespace play::roomart {
constexpr unsigned plaster = 0xf2e8d7, trim = 0xffedce;
constexpr unsigned walnut = 0x673f2c, pine = 0xb27545, oak = 0x92532f;
constexpr unsigned brass = 0xc39952, iron = 0x46453f, cream = 0xf6dfab;
constexpr unsigned red = 0xb64232, blue = 0x35638b, green = 0x328476, gold = 0xefaf40;

struct Model {
    Shapes parts;
    void block(Vec3 p, Vec3 s, unsigned c, double yaw = 0, double pitch = 0, double roll = 0) {
        parts.push_back({p, s, c, yaw, pitch, roll});
    }
    void trimBox(Vec3 p, Vec3 s, unsigned c, double yaw = 0, double pitch = 0, double roll = 0) {
        parts.push_back({p, s, c, yaw, pitch, roll, Form::Box, false});
    }
    void drum(Vec3 p, Vec3 s, unsigned c, double pitch = 0, double roll = 0) {
        parts.push_back({p, s, c, 0, pitch, roll, Form::Cylinder, false});
    }
    void oval(Vec3 p, Vec3 s, unsigned c, bool solid = false) {
        parts.push_back({p, s, c, 0, 0, 0, Form::Sphere, solid});
    }
};

Shapes desk() {
    Model m;
    // Salvaged plank top, apron, stretchers and a four-drawer pedestal.
    // A continuous support surface keeps the lamp level even over a plank seam.
    m.block({0, 0, 72.25}, {148, 70, 5.5}, oak);
    constexpr unsigned boards[] = {0xad6c3d, 0xb87847, 0xac7148, 0xb87540};
    for (int i = 0; i < 4; ++i) {
        m.trimBox({0, -26.25 + i * 17.5, 74.8}, {148, 17.3, .5}, boards[i]);
    }
    m.trimBox({0, 35, 73}, {147, 1, 1}, 0xd2965c);
    m.block({0, -29, 60}, {140, 5, 19}, walnut);
    m.block({46, 0, 34.75}, {43, 61, 69.5}, walnut);
    for (int i = 0; i < 4; ++i) {
        const double z = 12 + i * 16;
        m.trimBox({46, 31.5, z}, {40, 3, 14.5}, pine);
        m.trimBox({46, 33.3, z}, {35, .7, 10}, oak);
        for (double x : {38, 54}) {
            m.drum({x, 34.7, z}, {2.5, 2.5, 2.7}, brass, 0, 90);
        }
        m.trimBox({46, 36, z}, {18, 1.5, 1.5}, brass);
    }
    for (double y : {-27, 27}) {
        m.block({-63, y, 34.75}, {8, 8, 69.5}, oak);
    }
    m.block({-63, 0, 14}, {6, 54, 7}, pine);
    m.block({-63, 0, 61}, {7, 56, 15}, oak);
    m.trimBox({-13, 10, 75.3}, {69, 38, .6}, 0x345956);
    m.trimBox({-15, 10, 75.8}, {28, 21, .4}, 0xfff0ce, 7);
    m.trimBox({-19, 10, 76.06}, {9, 3, .1}, red, 7);
    m.trimBox({-22, 7.4, 76.06}, {3, 3, .1}, blue, 7);
    for (double x : {-22., -19., -16.}) {
        m.drum({x, 12 + (x + 19) * .12, 76.1}, {2.2, 2.2, .1}, iron);
    }
    m.drum({-10, 6, 76.1}, {4.5, 4.5, .1}, gold);
    m.trimBox({-9, 11, 76.5}, {16, 1, 1}, gold, 32);
    m.drum({-57, -18, 81}, {9, 9, 12}, 0x46667e);
    for (int i = 0; i < 4; ++i) {
        m.drum({-60 + i * 2., -18, 87}, {.9, .9, 15. + i}, i % 2 ? red : gold, 7 - i * 5.);
        m.oval({-61. + i * 2.65, -18, 95. + .5 * i}, {1, 1, 1.5}, cream);
    }
    return m.parts;
}

// The lamp base is the local origin. Renderers replace this silhouette with
// the detailed fixture, while pickup, placement and catalogue icons use it directly.
Shapes tableLamp() {
    Model m;
    auto lampPart = [&](double z, double diameter, double height, unsigned color) {
        m.drum({0, 0, z}, {diameter, diameter, height}, color);
        m.parts.back().solid = true;
    };
    lampPart(1.5, 21, 3, 0x593c2a);
    lampPart(5, 13, 4, 0x845d34);
    lampPart(21, 4, 28, 0x634530);
    lampPart(35.5, 40, 1, 0x553921);
    for (int i = 0; i < 6; ++i) {
        lampPart(37 + i * 2, 39. - i * (3. + .56 * i), 2, i % 2 ? 0x77993f : 0x85a74b);
    }
    lampPart(50.5, 3, 5, 0x634530);
    return m.parts;
}

Shapes chair() {
    Model m;
    for (double x : {-17., 17.}) {
        m.block({x, -16, 21}, {4, 4, 42}, oak);
        m.block({x, 16, 42}, {4, 4, 84}, oak);
        m.trimBox({x, 0, 19}, {2, 32, 3}, pine);
        m.oval({x, 16, 84}, {4, 4, 4}, pine);
    }
    m.block({0, 0, 43}, {42, 40, 4}, pine);
    m.block({0, 16, 79}, {34, 4, 8}, pine);
    for (int i = -2; i <= 2; ++i) {
        m.drum({i * 6., 16, 60}, {2.8, 2.8, 30}, oak);
    }
    return m.parts;
}

Shapes floorLamp() {
    Model m;
    m.drum({0, 0, 2}, {30, 30, 4}, walnut);
    m.parts.back().solid = true;
    m.drum({0, 0, 4.5}, {20, 20, 2}, brass);
    m.drum({0, 0, 70}, {3.5, 3.5, 134}, iron);
    m.parts.back().solid = true;
    m.drum({0, 0, 126}, {5, 5, 18}, brass);
    // Linen shade with bound edges and a pull chain.
    m.drum({0, 0, 146}, {39, 39, 29}, 0xffeabd);
    m.parts.back().solid = true;
    for (double z : {132., 160.}) {
        m.drum({0, 0, z}, {39.5, 39.5, 1.2}, 0xb58954);
    }
    m.drum({-12, 0, 121}, {.5, .5, 23}, brass);
    m.oval({-12, 0, 109}, {2, 2, 3}, walnut);
    m.oval({0, 0, 162}, {4, 4, 5}, brass);
    return m.parts;
}

Shapes games() {
    Model m;
    m.block({0, -15, 33}, {46, 3, 58}, walnut);
    for (double x : {-25, 25}) {
        m.block({x, 0, 33}, {4, 33, 58}, oak);
    }
    for (double z : {2, 64}) {
        m.block({0, 0, z}, {54, 34, 4}, pine);
    }
    m.block({0, 1.75, 33}, {46, 30.5, 4}, pine);
    constexpr unsigned covers[] = {0xb4332b, 0xf3b934, 0x316898, 0x3b7157, 0xb65437, 0x784268};
    for (int i = 0; i < 6; ++i) {
        const double z = 8 + i % 3 * 8 + (i / 3) * 31;
        const double w = 43 - (i % 3) * 5., x = 1. - (i % 3) * 2.;
        m.trimBox({x, 2, z}, {w, 28, 8}, covers[i]);
        m.trimBox({x, 2, z + 2.5}, {w + .5, 28.6, 3}, covers[(i + 1) % 6]);
        m.trimBox({x, 16.3, z - 1.5}, {w * .48, .7, 3.5}, cream);
        m.trimBox({x - w * .38, 16.3, z - 1.5}, {3.4, .6, 3.4}, gold, 0, 45);
    }
    return m.parts;
}

Shapes teddy() {
    Model m;
    constexpr unsigned fur = 0xb5763f, paw = 0xe5b57c, felt = 0x42281c;
    m.oval({0, -2, 11}, {17, 15, 21}, fur, true);
    m.oval({0, 4, 10.5}, {12, 6, 14}, paw);
    m.oval({0, 0, 25}, {21, 17, 17}, fur, true);
    m.oval({0, 7.4, 23}, {10, 5, 6}, paw);
    m.oval({0, 10, 24}, {3.2, 1.6, 2}, felt);
    m.trimBox({0, 9.9, 22.7}, {.3, .5, 2}, felt);
    m.oval({0, 7.5, 17.5}, {3, 3, 3}, red);
    for (double side : {-1., 1.}) {
        m.oval({8 * side, -1, 31}, {7, 5, 7}, fur);
        m.oval({8 * side, 1, 31}, {4.5, 2, 4.5}, paw);
        m.oval({4 * side, 7.3, 26.5}, {1.6, 1.6, 1.6}, felt);
        m.oval({9 * side, 1, 12}, {7, 9, 12}, fur);
        m.oval({6.5 * side, 6, 4.5}, {9, 11, 9}, fur, true);
        m.oval({6.5 * side, 10.5, 4.5}, {6, 3, 6}, paw);
        m.oval({2 * side, 7, 17.5}, {3.5, 2, 4}, red);
    }
    return m.parts;
}

Shapes futon() {
    Model m;
    m.block({0, 0, 23}, {85, 186, 9}, walnut);
    m.block({0, 0, 33}, {80, 184, 14}, 0x465b6c);
    m.drum({-40, 0, 33}, {14, 14, 184}, 0x465b6c, 0, 90);
    m.trimBox({-47, 0, 33}, {.5, 184, 1.3}, 0x869293);
    m.block({34, 0, 60}, {16, 184, 64}, 0x536979, 0, -11);
    m.trimBox({26, 0, 90.5}, {2, 184, 2}, 0x8a9896, 0, -11);
    for (double y : {-74, -37, 0, 37, 74}) {
        for (double z : {54, 74}) {
            m.drum({25 + (z - 60) * .195, y, z}, {3, 3, 1.8}, 0x384f5d, 79);
        }
    }
    for (double y : {-96, 96}) {
        for (double x : {-36, 36}) {
            m.block({x, y, 27}, {8, 7, 54}, oak);
        }
        m.block({0, y, 55}, {88, 10, 6}, pine);
        m.trimBox({0, y, 23}, {78, 6, 5}, pine);
        for (double x : {-23., -11.5, 0., 11.5, 23.}) {
            m.trimBox({x, y, 38}, {4, 4, 28}, oak);
        }
    }
    // Two plump cushions and a woven blanket folded over the seat edge.
    m.oval({7, -64, 57}, {25, 47, 39}, 0xd2933a);
    m.oval({6, 65, 58}, {26, 44, 41}, 0xa24d34);
    m.trimBox({-12, 42, 41}, {63, 42, 2}, 0x903f35);
    m.trimBox({-48, 42, 28.5}, {2, 42, 26}, 0x903f35);
    for (double y : {25, 29, 55, 59}) {
        m.trimBox({-12, y, 42.1}, {63, 1.6, .5}, cream);
        m.trimBox({-49.2, y, 28.5}, {.5, 1.6, 26}, cream);
    }
    for (int i = 0; i < 14; ++i) {
        m.trimBox({-48, 22 + i * 3., 14}, {1, 1, 4}, cream);
    }
    return m.parts;
}

Shapes records() {
    Model m;
    m.block({0, 0, 2}, {55, 74, 4}, oak);
    m.block({0, 0, 41}, {55, 74, 4}, pine);
    m.block({26, 0, 21.5}, {3, 73, 35}, walnut);
    for (double y : {-35, 35}) {
        for (double x : {-24, 24}) {
            m.block({x, y, 21.5}, {5, 4, 35}, oak);
        }
        for (double z : {8., 21.5, 35.}) {
            m.trimBox({0, y, z}, {54, 3, 9}, pine);
        }
    }
    // LP sleeves: grouped spines, a couple of faded paper labels.
    constexpr unsigned sleeve[] = {0x313337, 0x533f37, 0x8f422a, 0xbba17a, 0x2f4848, 0x524f3d};
    for (int i = 0; i < 28; ++i) {
        const double x = -8 - (i * 3) % 5, y = -29. + i * 2.14;
        m.trimBox({x, y, 20}, {31, 2., 32}, sleeve[(i * 5 + i / 5) % 6]);
        if (i % 3 == 1) {
            m.trimBox({x - 15.7, y, 23}, {.5, 1.4, 13}, cream);
        }
    }
    m.trimBox({-26, 0, 6}, {3, 70, 5}, pine);
    return m.parts;
}

Shapes television() {
    Model m;
    constexpr unsigned silver = 0xa6a7a3, bezel = 0x555c5e, glass = 0x26363b;
    m.block({0, 0, 2}, {45, 56, 4}, bezel);
    m.block({-10, 0, 27}, {30, 66, 49}, silver);
    m.block({11, 0, 27}, {14, 55, 42}, 0x808381);
    m.block({21, 0, 26}, {7, 41, 33}, bezel);
    m.trimBox({-25, 0, 29}, {2.5, 52, 40}, bezel);
    m.trimBox({-26, 0, 29}, {2, 48, 36}, glass);
    m.oval({-26, 0, 29}, {5, 49, 37}, 0x34474c);
    for (double side : {-1, 1}) {
        m.trimBox({-25.4, 29.5 * side, 29}, {1, 5, 37}, 0x85898a);
        for (int i = 0; i < 12; ++i) {
            m.trimBox({-26., 29.5 * side, 16. + i * 2.2}, {.4, 4, .8}, bezel);
        }
    }
    m.trimBox({-25.3, 0, 6}, {1, 21, 3.5}, 0x727776);
    for (int i = 0; i < 5; ++i) {
        m.trimBox({-26., -8. + i * 4, 6}, {1, 2.7, 1.6}, silver);
    }
    m.drum({-25.6, 25, 6}, {3, 3, 2}, bezel, 90);
    m.oval({-26, 21, 6}, {1, 1, 1}, 0xe64a2e);
    for (int i = 0; i < 9; ++i) {
        m.trimBox({10, -16. + 4 * i, 48.1}, {8, 1.8, .4}, iron);
    }
    return m.parts;
}

// 52 x 39 cm stackable totes. Their silhouettes identify the collection even
// at a distance; the loose miniatures are dressing, with retrieval on the bin.
Shapes bin(unsigned color, int contents) {
    Model m;
    m.block({0, 0, 2}, {48, 35, 4}, color);
    for (double side : {-1, 1}) {
        m.block({24 * side, 0, 16}, {2, 37, 32}, color);
        m.block({0, 17.5 * side, 16}, {46, 2, 32}, color);
        m.block({24.5 * side, 0, 32}, {3, 39, 4}, color);
        m.block({0, 18 * side, 32}, {46, 3, 4}, color);
        m.trimBox({0, 18.6 * side, 18}, {18, .6, 10}, trim);
        const double face = 19 * side;
        if (contents == 1) {
            for (double z : {16., 20.}) {
                m.trimBox({0, face, z}, {14, .5, .8}, iron);
            }
            for (int i = -2; i <= 2; ++i) {
                m.trimBox({3. * i, face, 18}, {1, .5, 7}, iron);
            }
        } else if (contents == 2) {
            m.trimBox({0, face, 18}, {12, .5, 2.5}, iron);
            m.trimBox({-3.75, face, 20}, {4.5, .5, 3}, iron);
            m.trimBox({4, face, 20}, {1.5, .5, 2}, iron);
            for (double dx : {-3.5, 3.5}) {
                m.drum({dx, face, 15.7}, {2.5, 2.5, .5}, iron, 0, 90);
            }
        } else if (contents == 3) {
            m.trimBox({0, face, 17}, {15, .5, 1.4}, iron);
            for (double dx : {-5., 5.}) {
                m.trimBox({dx, face, 18}, {1.5, .5, 8}, iron);
            }
            for (double dx : {-2.5, 2.5}) {
                m.trimBox({dx, face, 20}, {5.8, .5, 1}, iron, 0, dx * 10);
            }
        } else {
            m.trimBox({0, face, 18}, {10, .5, 2}, iron);
        }
        m.trimBox({0, 19.5 * side, 30}, {16, 2, 4}, 0x364f58);
        for (double x : {-20, 20}) {
            m.trimBox({x, 18.6 * side, 15}, {2, 1, 27}, color);
        }
    }
    if (contents == 0) {
        m.block({0, 0, 32.5}, {46, 33, 3}, 0xb1c7bc);
    } else {
        m.trimBox({0, 0, 14}, {46, 33, 20}, 0x253d40);
        for (int i = 0; i < 4; ++i) {
            const double y = -12. + i * 8;
            if (contents == 1) {
                const unsigned tint = i % 2 ? 0xd09654 : green;
                const double pitch = 7. - i * 5;
                m.trimBox({0, y, 29}, {40, 7.5, 3}, tint, 0, pitch);
                for (double side : {-2.4, 2.4}) {
                    m.trimBox({0, y + side, 31}, {40, .8, 1.5}, cream, 0, pitch);
                }
            } else if (contents == 2) {
                for (double x : {-9, 9}) {
                    m.trimBox({x, y, 26}, {15, 7, 4}, iron);
                    m.trimBox({x, y, 30}, {13, 6, 6}, i % 2 ? blue : red);
                    m.trimBox({x - 3, y, 34}, {7, 6, 2}, gold);
                    m.drum({x + 4, y, 34}, {3, 3, 4}, iron);
                }
            } else {
                m.trimBox({0, y, 26}, {42, 7, 4}, i % 2 ? blue : gold);
                for (double x : {-16, 0, 16}) {
                    m.trimBox({x, y, 31}, {5, 5, 9}, i % 2 ? gold : red);
                }
                m.trimBox({0, y, 36}, {40, 4, 2}, gold);
            }
        }
    }
    return m.parts;
}

void floorboards(Model& m, double depth, double width, double x = 0, double y = 0) {
    // The seam pattern is visual only. Each continuous slab carries the
    // player and toys, so snapping never depends on the joints in the boards.
    m.block({x + depth / 2, y + width / 2, -4.1}, {depth, width, 8}, walnut);
    constexpr unsigned maple[] = {0xc48b59, 0xc88d57, 0xb97e50, 0xca905d, 0xc28a5a, 0xc08956, 0xcc9460};
    const int count = static_cast<int>(std::ceil(width / 17));
    const double w = width / count;
    // Expose the shaded slab only in the hairline gaps.
    for (int i = 0; i < count; ++i) {
        double x0 = 0;
        for (int j = 0; x0 < depth; ++j) {
            double x1 = std::min(depth, x0 + (j == 0 ? 75 + (71 * i) % 144 : 200 + (17 * i + 7 * j) % 51));
            if (depth - x1 < 40) {
                x1 = depth;
            }
            m.trimBox({x + (x0 + x1) / 2, y + w * (i + .5), -.29}, {x1 - x0 - .12, w - .13, .58},
                      maple[(i * 13 + j * 5 + i * j) % 7]);
            x0 = x1;
        }
    }
}

void skirting(Model& m, Vec3 mid, Vec3 inward, double span, double yaw) {
    // Walnut base with a small stepped cap. Heights are measured up from the floor.
    m.trimBox(mid + inward * .95 + Vec3{0, 0, 5.25}, {span, 1.9, 10.5}, walnut, yaw);
    m.trimBox(mid + inward * .75 + Vec3{0, 0, 11}, {span, 1.5, 1}, 0x854e32, yaw);
    m.trimBox(mid + inward * 1.35 + Vec3{0, 0, 1.2}, {span, 2.7, 2.4}, 0x522e22, yaw);
}

void wallPanel(Model& m, Vec3 a, Vec3 b, Vec3 inward, double height, bool crown = true) {
    const Vec3 mid = (a + b) * .5;
    const double span = (b - a).length();
    const double yaw = a.x == b.x ? 90 : 0;
    m.block(mid - inward * 5 + Vec3{0, 0, height / 2}, {span, 10, height}, plaster, yaw);
    skirting(m, mid, inward, span, yaw);
    if (crown) {
        m.trimBox(mid + inward * 2.5 + Vec3{0, 0, height - 3}, {span, 5, 6}, trim, yaw);
    }
}

// Symmetric sash, casings and the curtain rod share the futon's centreline.
void window(Model& m, const Room& room) {
    const double x = room.depth, y = room.futonY();
    m.trimBox({x - 2, y, 164}, {4, 174, 125}, trim);
    m.trimBox({x - 4.25, y, 164}, {.5, 158, 113}, 0xc9edf1);
    m.trimBox({x - 6, y, 164}, {4, 4, 113}, trim);
    m.trimBox({x - 6, y, 164}, {4, 158, 5}, trim);
    m.trimBox({x - 7.5, y, 102}, {15, 183, 5}, trim);
    m.trimBox({x - 4, y, 98}, {8, 174, 3}, 0xe0caaa);
    for (int i = 0; i < 7; ++i) {
        m.trimBox({x - 7, y, 219. - i * 4.3}, {4, 158, 4}, 0xe9d7b3, 0, -31);
    }
    m.drum({x - 11, y, 229}, {3, 3, 227}, walnut, 0, 90);
    for (double side : {-1., 1.}) {
        m.oval({x - 11, y + 114 * side, 229}, {7, 8, 7}, brass);
        for (int i = 0; i < 7; ++i) {
            const double fold = y + side * (70 + 6 * i), offset = i % 2 ? 12 : 9;
            m.trimBox({x - offset, fold, 164}, {4, 6.1, 125}, i % 2 ? 0x935244 : 0xab6452);
            m.trimBox({x - offset - 2, fold, 110}, {.5, 6, 1.4}, 0xdba875);
            m.drum({x - 11, fold, 227}, {1.7, 1.7, 6}, brass);
        }
    }
}

void clockFace(Model& m) {
    const double x = Room::clockX;
    m.drum({x, 3, 169}, {44, 44, 6}, walnut, 0, 90);
    m.drum({x, 6, 169}, {41, 41, 1}, brass, 0, 90);
    m.drum({x, 6.5, 169}, {39, 39, 1}, cream, 0, 90);
    for (int i = 0; i < 12; ++i) {
        const double angle = i * 30.;
        m.trimBox({x + 16 * std::sin(rad(angle)), 7.25, 169 + 16 * std::cos(rad(angle))},
                  {1.2, .6, i % 3 ? 2.5 : 4.}, iron, 0, -angle);
    }
    m.trimBox({x - 6, 7.6, 172.5}, {1.1, .8, 14}, iron, 0, 60);
    m.trimBox({x + 4, 7.6, 171.3}, {1.7, .8, 9.5}, iron, 0, -60);
    m.oval({x, 8, 169}, {3, 2, 3}, brass);
}

void phoneWall(Model& m, const Room& r) {
    const double len = r.depth - r.recessDepth, w = r.width;
    const Vec3 cap = r.phoneSpot();
    const double depth = r.ledgeDepth, face = w - depth + 3;
    // Frame out the bottom half and cap it with a continuous wooden shelf.
    m.block({cap.x, w + 5, r.height / 2}, {len, 10, r.height}, plaster);
    m.trimBox({cap.x, w - 2.5, r.height - 3}, {len, 5, 6}, trim);
    m.block({cap.x, (w + face) / 2, (cap.z - 4) / 2}, {len, w - face, cap.z - 4}, plaster);
    skirting(m, {cap.x, face, 0}, {0, -1, 0}, len, 0);
    m.block(cap - Vec3{0, 0, 2}, {len, depth, 4}, 0x9c5a33);
    m.parts.back().shelf = true;
    m.trimBox({cap.x, face - 1, cap.z - 5}, {len, 2, 2}, walnut);
    m.trimBox({cap.x, face - .6, cap.z - 6.7}, {len, 1.2, 1.4}, 0x805031);
    m.trimBox({cap.x, w - depth, cap.z - 1}, {len, .25, .6}, 0xc68c55);
}

void utilityWall(Model& m, double x, double y, double width, double height) {
    constexpr unsigned copper = 0xb57148, steel = 0x8e9996, oxide = 0x537873;
    for (double dx : {-width * .39, -width * .24, width * .34}) {
        m.drum({x + dx, y - 7, height / 2}, {5, 5, height}, copper);
        m.drum({x + dx, y - 7, height - 1}, {9, 9, 2}, oxide);
        for (double z : {25., 68., 101.}) {
            m.drum({x + dx, y - 7, z}, {7, 7, 4}, oxide);
            m.trimBox({x + dx, y - 3, z}, {11, 6, 4}, steel);
        }
    }
    m.drum({x - width * .025, y - 9, 83}, {6, 6, width * .73}, copper, 90);
    const double right = x + width / 2;
    m.drum({(Room::stairOutsideX() + right) / 2, y - 7, 105}, {3, 3, right - Room::stairOutsideX()}, steel, 90);
    // Supply shutoff handwheel and a pressure gauge projecting from the pipe.
    for (double dx : {-20, 19}) {
        m.drum({x + dx, y - 9, 83}, {10, 10, 10}, brass, 90);
        m.drum({x + dx, y - 14, 83}, {5, 5, 12}, oxide, 0, 90);
    }
    for (int i = 0; i < 12; ++i) {
        const double angle = 30. * i;
        m.trimBox({x - 20 + 11 * std::cos(rad(angle)), y - 21, 83 + 11 * std::sin(rad(angle))}, {6, 2.4, 2.4}, red,
                  0, angle + 90);
    }
    for (double angle : {0, 60, 120}) {
        m.trimBox({x - 20, y - 21, 83}, {22, 2, 2}, red, 0, angle);
    }
    m.drum({x - 20, y - 22, 83}, {5, 5, 4}, steel, 0, 90);
    m.drum({x + 19, y - 20, 83}, {22, 22, 6}, iron, 0, 90);
    m.drum({x + 19, y - 23, 83}, {19, 19, 1}, trim, 0, 90);
    for (int i = -4; i <= 4; ++i) {
        const double angle = i * 28.;
        m.trimBox({x + 19 + 7.5 * std::sin(rad(angle)), y - 24, 83 + 7.5 * std::cos(rad(angle))}, {.8, .6, 2},
                  i > 2 ? red : iron, 0, angle + 90);
    }
    m.trimBox({x + 17, y - 24, 85.5}, {7, .6, 1}, red, 0, 129);
    m.oval({x + 19, y - 24, 83}, {2, 1, 2}, iron);
}

void closet(Model& m, const Room& r) {
    const double x = r.closetX(), y = r.shortWall(), width = r.closetWidth, depth = r.closetDepth;
    const double landing = r.closetHeight;
    m.block({x, y + 5, (landing + 138) / 2}, {92, 10, landing - 138}, plaster);
    m.trimBox({x, y - 1, 142}, {108, 3, 8}, trim);
    m.trimBox({x, y - 2, 146}, {111, 5, 2}, 0xc69c6b);
    m.trimBox({x, y + 5, .25}, {92, 11, .5}, oak);
    for (double side : {-1, 1}) {
        m.trimBox({x + side * 50, y - 1, 69}, {8, 3, 138}, trim);
        m.trimBox({x + side * 45, y + 5, 69}, {2, 10, 138}, oak);
    }
    // The flat landing spans the pipe wall all the way to the outside of
    // the lower flight. Turn right past the door to get under that flight.
    const double outer = r.stairOutsideX(), inner = r.stairWallX;
    const double right = x + width / 2, span = right - outer, mid = (right + outer) / 2;
    if (right < r.recessDepth - 10) {
        m.block({right + 5, y + (depth + 10) / 2, landing / 2}, {10, depth - 10, landing}, 0xb1a693);
    }
    m.block({inner / 2, y + 5, landing / 2}, {-inner, 10, landing}, 0xb1a693);
    m.block({mid, y + depth / 2, -4}, {span, depth, 8}, 0x9a9183);
    m.block({mid, y + depth + 5, landing / 2}, {span, 10, landing}, 0xb9ae9b);
    m.block({mid, y + depth / 2, landing + 6}, {span, depth, 12}, 0xc7bba4);
    // Dry concrete upstand at the exact transition into the stair recess.
    const Shape ridge = r.ridge();
    m.parts.push_back(ridge);
    for (double side : {-1., 1.}) {
        m.trimBox({ridge.center.x, y + side * (ridge.size.y / 2 - .24), ridge.size.z - .11},
                  {ridge.size.x, .48, .26}, 0xbba993);
    }
    m.trimBox({ridge.center.x, y, ridge.size.z - .07}, {ridge.size.x, ridge.size.y - .96, .18}, 0xc9baa6);
    m.drum({x, y + 56, landing - 4}, {18, 18, 8}, iron);
    m.oval({x, y + 56, landing - 10}, {14, 14, 12}, 0xfff1cd);
    utilityWall(m, x, y + depth, width, landing);
}

// Local X of the inclined panel points toward the low door (+Y). Offset
// the slab along its normal so its *visible* face meets the clearance plane.
void stairSlope(Model& m, const Room& r) {
    const double end = r.shortWall(), start = r.slopeStart(), span = r.recessDepth;
    const double low = r.closetHeight, high = r.height, angle = r.slopeDegrees;
    const double length = std::hypot(end - start, high - low);
    const Vec3 middle{span / 2, (start + end) / 2, (high + low) / 2};
    const Vec3 normal{0, std::sin(rad(angle)), std::cos(rad(angle))};
    m.trimBox(middle + normal * 4, {length + .3, span, 8}, 0xfff1db, 90, -angle);
    m.parts.back().traceOnly = true;
    // Carry the crown moulding right across the triangular cheek.
    m.trimBox({span + 2.5, middle.y, high - 3}, {5, end - start + .1, 6}, trim);
    // The visible triangular cheek closes the void on the room side.
    // Its lower edge is concealed in the diagonal casing.
    const int strips = int(std::ceil((high - low) / 2));
    const double rise = (high - low) / strips;
    for (int i = 0; i < strips; ++i) {
        const double run = (i + .5) * rise / r.slopeTangent();
        m.trimBox({span - 3, end - run / 2, low + (i + .5) * rise}, {6, run, rise + .03}, plaster);
        m.parts.back().traceOnly = true;
    }
    for (double x : {2., span - 2.5}) {
        m.trimBox({x, middle.y, middle.z}, {length + 2, 9, 5}, trim, 90, -angle);
    }
    m.trimBox({span / 2, start, high - 1}, {span, 5, 3}, trim);
    m.trimBox({span / 2, end - 2.5, low - 3}, {span, 5, 6}, trim);
}

void ceilingLamp(Model& m, Vec3 light, double diameter) {
    m.drum(light + Vec3{0, 0, 26}, {diameter, diameter, 8}, 0x926743);
    m.drum(light + Vec3{0, 0, 22}, {diameter - 1, diameter - 1, 2}, brass);
    m.oval(light + Vec3{0, 0, 20}, {diameter - 3, diameter - 3, 12}, 0xfff1cd);
}

// The short hall faces the lower flight. Descending in -Y puts the
// playroom immediately to the right. The front landing is above the closet.
void stairHall(Model& m, const Room& r) {
    const double y = r.shortWall(), landing = r.closetHeight + r.deckThickness;
    const double back = y + r.closetDepth;
    const double top = landing + 228;
    constexpr double aisle = Room::stairWidth, centre = Room::stairCenterX();
    // Jamb, casing and threshold at the bottom of the stairs.
    m.block({-5, 59, (206 + r.height) / 2}, {10, 98, r.height - 206}, plaster);
    m.block({-5, 59, -4}, {10, 98, 8}, pine);
    for (double edge : {5, 113}) {
        m.trimBox({2, edge, 103}, {4, 10, 206}, trim);
        m.trimBox({-5, edge == 5 ? 11. : 107., 103}, {10, 2, 206}, trim);
    }
    m.trimBox({2, 59, 211}, {4, 118, 10}, trim);
    m.trimBox({1.5, 130, 117}, {3, 8, 12}, trim);
    m.trimBox({3.5, 130, 117}, {1.5, 3, 4}, walnut, 0, 15);

    // Lower landing and staircase. Only the bottom landing is walkable.
    const double foot = r.stairFoot();
    m.block({centre, foot / 2, -4}, {aisle, foot, 8}, oak);
    m.block({centre, -5, top / 2}, {aisle, 10, top}, plaster);
    m.block({-5, y / 2, (r.height + top) / 2}, {10, y, top - r.height}, plaster);
    m.block({centre - aisle / 2 - 5, back / 2, top / 2}, {10, back, top}, plaster);
    m.block({centre, back / 2, top + 5}, {aisle, back, 10}, trim);
    skirting(m, {r.stairOutsideX(), foot / 2, 0}, {1, 0, 0}, foot, 90);
    const double run = r.stairRun(), rise = r.stairRise();
    const double firstOpen = foot + run;
    m.block({centre, (firstOpen + y) / 2, -4}, {aisle, y - firstOpen, 8}, 0x9a9183);
    // Each tread is also a ceiling panel. A closed riser between adjacent
    // panels keeps the two spaces separated without filling the void below.
    for (int i = 1; i <= r.risers; ++i) {
        const double h = i * rise;
        const double edge = foot + (i - 1) * run;
        const double underside = std::max(0., h - r.deckThickness);
        const double lower = std::max(0., h - rise - r.deckThickness);
        m.block({centre, edge - 1, (lower + h) / 2}, {aisle, 2, h - lower}, 0x9b6039);
        if (i == r.risers) {
            break;
        }
        m.block({centre, edge + run / 2, (underside + h) / 2}, {aisle, run, h - underside}, 0xb1825d);
        m.trimBox({centre, edge + run / 2 - 1, h - 1}, {aisle, run + 2, 2}, oak);
        m.trimBox({centre, edge + run / 2, h + .5}, {72, run, 1}, 0x7c4340);
        if (i > 1) {
            m.trimBox({centre, edge + 2.5, underside - .6}, {aisle, 3, 1.2}, oak);
            for (double side : {-1., 1.}) {
                const double x = centre + side * (aisle / 2 - 3);
                m.trimBox({x, edge + run / 2, underside - 1.5}, {6, run, 3}, walnut);
                m.trimBox({x, edge, underside - rise / 2}, {6, 2, rise}, walnut);
            }
        }
    }
    for (int i : {1, 4, 8}) {
        m.trimBox({centre - 48, foot + i * run, 85 + i * rise}, {8, 3, 4}, brass);
    }
    m.trimBox({centre - 44, (foot + y) / 2, 85 + (landing - rise) / 2},
              {std::hypot(y - foot, landing - rise) + 12, 5, 5}, walnut, 90, deg(std::atan2(rise, run)));

    // Front landing and upper flight share the closet height and stair angle.
    // Treads occupy the void behind the continuous plaster slope.
    const double span = r.recessDepth;
    const double flight = span - 10; // clear the outside face of the return wall
    const double landingX = (flight + r.stairOutsideX()) / 2, landingSpan = flight - r.stairOutsideX();
    m.block({landingX, y + r.closetDepth / 2, landing - 3.5}, {landingSpan, r.closetDepth, 7}, oak);
    m.block({landingX, back + 5, landing + 115}, {landingSpan, 10, 230}, plaster);
    m.trimBox({span / 2 - 48, back - 2, landing + 102}, {96, 4, 204}, walnut);
    m.trimBox({span / 2 - 48, back - 5, landing + 150}, {76, 3, 80}, 0xb3d3db);
    m.oval({span / 2 - 12, back - 8, landing + 92}, {6, 6, 6}, brass);
    m.block({(flight + r.stairWallX) / 2, back / 2, top + 5}, {flight - r.stairWallX, back, 10}, trim);
    m.trimBox({span - 5, back / 2, (r.height + top) / 2}, {10, back, top - r.height}, plaster);
    const double upperRun = landing / (10 * r.slopeTangent());
    for (int i = 0; i < 10; ++i) {
        const double z = landing + (i + 1) * landing / 10;
        m.trimBox({flight / 2, y - (i + .5) * upperRun, z - 8}, {flight, upperRun, 16}, oak);
    }
}

Shapes accessDoor() {
    Model m;
    m.block({46, 0, 68.5}, {91, 4, 136}, 0xc6955d);
    for (double side : {-1, 1}) {
        for (double z : {35, 101}) {
            m.trimBox({46, 2 * side, z}, {74, 1, 54}, oak);
            m.trimBox({46, 2.6 * side, z}, {71, 1, 51}, 0xaf7749);
            m.trimBox({46, 3.1 * side, z}, {65, 1, 45}, 0xc48f58);
        }
        m.drum({83, 3 * side, 68}, {9, 9, 2}, walnut, 0, 90);
        m.drum({83, 5 * side, 68}, {2.5, 2.5, 4}, brass, 0, 90);
        m.oval({83, 8 * side, 68}, {6, 6, 6}, brass);
    }
    for (double z : {22, 116}) {
        m.drum({1, 0, z}, {3, 3, 12}, brass);
    }
    return m.parts;
}
} // namespace play::roomart

namespace play {
double Room::ledgeHeight() const {
    // A ramp from the floor and a stack standing on the cap share one elevation grid.
    return std::ceil(height / (2 * railRise)) * railRise;
}

Room makeRoom(double depth, double width, double height, RoomOptions options) {
    using namespace roomart;
    Room r;
    r.depth = std::max(480., depth);
    r.width = std::max(540., width);
    r.height = std::max(232., height);
    const double d = r.depth, w = r.width, h = r.height;
    // Keep a useful desk wall, return, and three-tote bay even for small custom plans.
    r.recessDepth = std::clamp(options.recessDepth, 200., d - 180);
    r.recessWidth = std::clamp(options.recessWidth, 166., w - 360);
    r.closetWidth = std::clamp(options.closetWidth, 180., r.recessDepth - 20);
    r.closetDepth = std::clamp(options.closetDepth, 156., r.recessWidth - 10);
    r.closetHeight = std::clamp(options.closetHeight, 150., 172.);
    const double minPitch = deg(std::atan2(h - r.closetHeight, r.shortWall() - 125));
    r.slopeDegrees = std::clamp(options.slopeDegrees, std::max(20., minPitch), std::max(70., minPitch));
    const double corner = r.recessDepth, wall = r.shortWall();
    const double writing = .49 * d, utility = r.closetX(), couch = r.futonY();
    Model m;
    floorboards(m, d, wall);
    floorboards(m, d - corner, r.recessWidth, corner, wall);
    m.block({d / 2, wall / 2, h + 4}, {d, wall, 8}, 0xfff1db);
    m.block({(corner + d) / 2, (wall + w) / 2, h + 4}, {d - corner, w - wall, 8}, 0xfff1db);
    ceilingLamp(m, r.mainLight(), 45);
    ceilingLamp(m, r.wingLight(), 32);
    wallPanel(m, {0, 0, 0}, {d, 0, 0}, {0, 1, 0}, h);
    wallPanel(m, {d, 0, 0}, {d, w, 0}, {-1, 0, 0}, h);
    phoneWall(m, r);
    wallPanel(m, {corner, wall + .1, 0}, {corner, w, 0}, {1, 0, 0}, h);
    wallPanel(m, {0, wall, 0}, {utility - 46, wall, 0}, {0, -1, 0}, r.closetHeight, false);
    wallPanel(m, {utility + 46, wall, 0}, {corner, wall, 0}, {0, -1, 0}, r.closetHeight, false);
    wallPanel(m, {0, 0, 0}, {0, 10, 0}, {1, 0, 0}, h);
    wallPanel(m, {0, 108, 0}, {0, wall, 0}, {1, 0, 0}, h);
    stairSlope(m, r);
    stairHall(m, r);
    r.spawn = {-8, 58, 0};
    r.spawnYaw = 28;
    window(m, r);
    clockFace(m);
    // Duplex wall outlets on the back wall.
    for (double y : {couch + 132, w - 148}) {
        m.trimBox({d - 1, y, 34}, {1.5, 8, 12}, trim);
        for (double z : {31.5, 36.5}) {
            m.drum({d - 1.9, y, z}, {4.2, 4.2, .6}, 0xd8c7a4, 90);
            for (double side : {-1., 1.}) {
                m.trimBox({d - 2.3, y + side * .8, z}, {.3, .3, 1.5}, iron);
            }
        }
    }

    closet(m, r);
    r.hinge = {utility - 46, wall + 10, 0};
    r.openYaw = 165; // Fold back past the turn into the stair bay.
    r.door = accessDoor();
    r.shell = std::move(m.parts);

    auto furnish = [&](const char* key, const char* label, Shapes shapes, Vec3 at, double yaw = 0) {
        r.items.push_back({key, label, "Furniture", std::move(shapes)});
        r.objects.push_back({key, {at, yaw}});
    };
    const Vec3 deskSpot{writing, 38, 0};
    furnish("desk", "Pine writing desk", desk(), deskSpot);
    furnish("games", "Board game shelf", games(), {120, 21, 0});
    furnish("futon", "Denim futon", futon(), {d - 51, couch, 0});
    const Vec3 recordsSpot{corner + 55, w - r.ledgeDepth - 55, 0};
    furnish("crate", "Record crate", records(), recordsSpot, 135);
    furnish("tv", "Silver CRT", television(), recordsSpot + Vec3{0, 0, 43}, 135);
    furnish("bin.misc", "Keepsake tote", bin(0x517d7c, 0), {58, 25, 0});
    const double shelf = wall + r.closetDepth - 53;
    const double offset = std::min(62., r.closetWidth / 2 - 29);
    r.objects.push_back({"bin.misc", {{utility + offset, shelf, 0}, 0}});
    furnish("bin.track", "Track tote", bin(green, 1), {utility - offset, shelf, 0});
    furnish("bin.trains", "Train tote", bin(red, 2), {utility, shelf, 0});
    furnish("bin.structures", "Structure tote", bin(blue, 3), {utility + offset, shelf, 34});
    r.items.push_back({"bear", "Teddy bear", "Toys", teddy()});
    r.objects.push_back({"bear", {{120, 20, 66}, 17}});
    furnish("phone", "Rotary telephone", rotaryPhoneShapes(), r.phoneSpot());
    furnish("desk.lamp", "Jade table lamp", tableLamp(), deskSpot + Room::deskLamp);
    // Keep these keys for existing layouts and optional catalogue use.
    r.items.push_back({"chair", "Pine desk chair", "Furniture", chair()});
    r.items.push_back({"floorlamp", "Brass reading lamp", "Furniture", floorLamp()});
    return r;
}
} // namespace play
