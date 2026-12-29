#pragma once
#include "Rail.h"

namespace play {
// One reusable, local-space surface per track type, level and switch state.
// Unreal and SDL share the visible mould. Cosmetic joints never affect collision.
struct TrackVertex {
    Vec3 position, normal;
    unsigned color;
};
struct TrackMesh {
    std::vector<TrackVertex> vertices;
    std::vector<unsigned> indices;
};
TrackMesh trackMesh(const RailDef& def, bool raised, int branch);
} // namespace play
