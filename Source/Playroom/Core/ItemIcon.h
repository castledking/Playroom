#pragma once

#include "Shapes.h"

namespace play {
// Top row first, straight-alpha sRGB. Cache the result per catalogue item.
struct ItemIcon {
    int size;
    std::vector<uint8_t> rgba;
};
ItemIcon renderItemIcon(const std::string& key, const Shapes& shapes, int size);
} // namespace play
