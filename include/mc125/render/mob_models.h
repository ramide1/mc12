#pragma once

#include "mc125/render/chunk_mesher.h"
#include "mc125/world/mobs.h"

#include <vector>

namespace mc125::render {

// Builds an articulated multi-part 3D mesh (head, torso, limbs) for a single
// MC 1.2.5 mob with walk-cycle limb swing animation and mob-specific palette.
[[nodiscard]] chunk_mesh build_mob_mesh(const world::passive_mob& mob,
                                        float walk_phase = 0.0F);

// Combines articulated meshes for all active mobs in mob_manager.
[[nodiscard]] chunk_mesh build_all_mobs_mesh(const world::mob_manager& mobs,
                                             float walk_phase = 0.0F);

}  // namespace mc125::render
