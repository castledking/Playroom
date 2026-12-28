#pragma once
#include "Rail.h"

namespace play {
// One reusable, local-space surface per track type, level and switch state.
// The collision and SDL recipes remain separate from the high detail mesh.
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
