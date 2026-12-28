#pragma once
#include "Frame.h"

namespace play::hudStyle {
constexpr unsigned spruce = 0x123e3b, deep = 0x102f30, jade = 0x20685d, mint = 0x9de4c9;
constexpr unsigned cream = 0xfff8e9, paper = 0xf6efdf, white = 0xfffdf7, line = 0xe0d6c3, muted = 0x4d6661;
constexpr unsigned gold = 0xffca61, amber = 0xefa72e, coral = 0xf67c54, pale = 0xffedbc;
using Align = TextAlign;

struct Paint {
    Frame& out;

    void box(double x, double y, double w, double h, unsigned color, double radius = 0., double alpha = 1.) {
        out.hud.push_back({x, y, w, h, color, alpha, {}, radius});
    }
    void label(double x, double y, double w, double h, const std::string& value, unsigned color, bool bold = false,
               Align align = Align::Left) {
        if (!value.empty()) {
            out.hud.push_back({x, y, w, h, color, 1., value, 0., bold, align});
        }
    }
    void center(double x, double y, double w, double h, const std::string& value, unsigned color,
                bool bold = true) {
        label(x, y, w, h, value, color, bold, Align::Center);
    }
    void icon(double x, double y, double size, const Item& item, double alpha = 1.) {
        out.hud.push_back({x, y, size, size, 0xffffff, alpha, {}, 0., false, Align::Center, &item});
    }
    void mark(double x, double y) {
        box(x, y + 5, 9, 21, coral, 2);
        box(x + 12, y + 11, 9, 15, gold, 2);
        box(x + 24, y, 9, 26, mint, 2);
    }
    void shadow(double x, double y, double w, double h, double r) {
        box(x - 3, y + 6, w + 6, h + 2, 0x0c2424, r + 3, .13);
        box(x, y + 4, w, h, 0x0c2424, r, .22);
    }
    void key(double x, double y, double w, const std::string& name) {
        box(x, y, w, 26, 0x345956, 6);
        center(x + 3, y + 3, w - 6, 20, name, white);
    }
};

} // namespace play::hudStyle
