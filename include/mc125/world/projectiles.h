#pragma once

#include "mc125/world/chunk.h"
#include "mc125/world/mobs.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace mc125::world {

enum class projectile_kind : std::uint8_t {
    arrow = 0,
    snowball = 1,
    egg = 2,
    ender_pearl = 3,
};

struct projectile {
    projectile_kind kind{projectile_kind::arrow};
    std::int32_t entity_id{0};
    double x{0.0};
    double y{0.0};
    double z{0.0};
    double vx{0.0};
    double vy{0.0};
    double vz{0.0};
    std::int16_t damage{6};
    bool in_ground{false};
    int age_ticks{0};
};

// Clean-room arrow projectile simulation (gravity, drag, block stick, mob hit).
class projectile_manager {
public:
    static constexpr int max_age_ticks = 1200;

    std::int32_t spawn_arrow(double x, double y, double z,
                             double vx, double vy, double vz,
                             std::int16_t damage = 6);

    std::int32_t spawn_throwable(projectile_kind kind,
                                 double x, double y, double z,
                                 double vx, double vy, double vz);

    // Advances projectiles by 1 game tick and resolves collisions against world & mobs.
    // Returns number of mobs hit during this tick.
    std::size_t tick(const world_cache& world, mob_manager& mobs);
    // Resolves flying arrows colliding with player position; removes hitting arrows and returns damage.
    std::int16_t check_player_hit(double px, double py, double pz, double radius = 0.65);

    [[nodiscard]] const std::vector<projectile>& all() const noexcept { return projectiles_; }
    [[nodiscard]] std::size_t size() const noexcept { return projectiles_.size(); }
    [[nodiscard]] bool empty() const noexcept { return projectiles_.empty(); }

private:
    std::int32_t next_id_{30000};
    std::vector<projectile> projectiles_;
};

}  // namespace mc125::world
