#pragma once

#include "mc125/render/chunk_mesher.h"
#include "mc125/render/frustum.h"
#include "mc125/world/mobs.h"

#include <cstdint>
#include <vector>

namespace mc125::render {

enum class non_mob_entity_kind : std::uint8_t {
    minecart,
    boat,
    exp_orb,
    painting,
    primed_tnt,
    falling_block,
};

// Builds an articulated multi-part 3D mesh (head, torso, limbs) for a single
// MC 1.2.5 mob with walk-cycle limb swing, hurt flash (red tint), attack swing,
// and death tilt animations.
[[nodiscard]] chunk_mesh build_mob_mesh(const world::passive_mob& mob,
                                        float walk_phase = 0.0F);

// Combines articulated meshes for all active mobs in mob_manager.
[[nodiscard]] chunk_mesh build_all_mobs_mesh(const world::mob_manager& mobs,
                                             float walk_phase = 0.0F);

// Combines articulated meshes only for mobs whose AABB intersects the view frustum.
[[nodiscard]] chunk_mesh build_all_mobs_mesh(const world::mob_manager& mobs,
                                             float walk_phase,
                                             const view_frustum& frustum);

// Builds a 3D mesh for non-mob entities (minecart, boat, exp orb, painting, primed TNT, falling block).
[[nodiscard]] chunk_mesh build_non_mob_entity_mesh(non_mob_entity_kind kind,
                                                   float x, float y, float z,
                                                   float yaw_deg = 0.0F);

// Builds a first-person held-item / arm view model mesh with swing and walk bobbing.
[[nodiscard]] chunk_mesh build_first_person_hand_mesh(float swing_phase,
                                                      float walk_phase,
                                                      std::int16_t held_item_id = -1);

}  // namespace mc125::render
