#pragma once

#include "mc125/world/chunk.h"

namespace mc125::world {

// Axis-aligned player bounding box (MC 1.2.5 dimensions: 0.6 x 1.8, eye 1.62 above feet).
struct player_body {
    static constexpr double half_width = 0.3;
    static constexpr double height = 1.8;
    static constexpr double eye_height = 1.62;

    double x{0.0};
    double y{0.0};  // feet position
    double z{0.0};
    double vx{0.0};
    double vy{0.0};
    double vz{0.0};
    bool on_ground{false};

    [[nodiscard]] double eye_y() const noexcept { return y + eye_height; }
};

// Returns true if the player's AABB intersects any solid block in world_cache.
[[nodiscard]] bool collides_with_world(const world_cache& world,
                                       double x, double y, double z) noexcept;

// Advances player physics by dt seconds with gravity, jumping, and axis-separated AABB collision.
void step_player_physics(player_body& body,
                         const world_cache& world,
                         double wish_dx,
                         double wish_dz,
                         bool jump,
                         double dt) noexcept;

}  // namespace mc125::world
