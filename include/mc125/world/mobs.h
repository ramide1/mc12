#pragma once

#include "mc125/rng/java_random.h"
#include "mc125/world/chunk.h"
#include "mc125/world/entity_tracker.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace mc125::world {

enum class mob_type : std::uint8_t {
    creeper = 50,
    skeleton = 51,
    spider = 52,
    zombie = 54,
    slime = 55,
    ghast = 56,
    zombie_pigman = 57,
    enderman = 58,
    cave_spider = 59,
    silverfish = 60,
    blaze = 61,
    magma_cube = 62,
    ender_dragon = 63,
    pig = 90,
    sheep = 91,
    cow = 92,
    chicken = 93,
    squid = 94,
    wolf = 95,
    snow_golem = 97,
    ocelot = 98,
    iron_golem = 99,
    villager = 120,
};

[[nodiscard]] constexpr bool is_hostile_mob(mob_type type) noexcept {
    return type == mob_type::creeper || type == mob_type::skeleton ||
           type == mob_type::spider || type == mob_type::zombie ||
           type == mob_type::slime || type == mob_type::ghast ||
           type == mob_type::enderman || type == mob_type::cave_spider ||
           type == mob_type::silverfish || type == mob_type::blaze ||
           type == mob_type::magma_cube || type == mob_type::ender_dragon;
}

struct passive_mob {
    std::int32_t entity_id{0};
    mob_type type{mob_type::pig};
    double x{0.0};
    double y{0.0};
    double z{0.0};
    double vx{0.0};
    double vy{0.0};
    double vz{0.0};
    float yaw_deg{0.0F};
    std::int16_t health{10};
    int wander_ticks_left{0};
    int attack_cooldown_ticks{0};
    int hurt_ticks{0};
    int attack_swing_ticks{0};
    int fuse_ticks{0};
    int death_ticks{0};
    bool tamed{false};
};

// Lightweight clean-room passive mob manager with deterministic Java-RNG wander AI.
class mob_manager {
public:
    explicit mob_manager(std::int64_t seed = 0) : rng_(seed) {}

    std::int32_t spawn(mob_type type, double x, double y, double z);
    void tick(const world_cache& world);
    // Advances mobs with optional player target for hostile chase & melee attacks.
    // Returns total damage dealt to the target during this tick.
    std::int16_t tick_with_target(const world_cache& world, double tx, double ty, double tz);
    [[nodiscard]] bool damage(std::int32_t entity_id, std::int16_t amount);
    // Applies vanilla-style horizontal + upward knockback impulse to a living mob.
    [[nodiscard]] bool apply_knockback(std::int32_t entity_id, double dir_x, double dir_z,
                                       double strength = 0.4);
    // Checks vanilla MC 1.2.5 light-level & clearance rules for spawning a mob.
    [[nodiscard]] static bool can_spawn_mob_at(const world_cache& world, mob_type type,
                                               int x, int y, int z) noexcept;
    // Attempts to tame a wolf (bone 352) or ocelot (raw fish 349).
    [[nodiscard]] bool try_tame(std::int32_t entity_id, std::int16_t item_id);
    void sync_to_tracker(entity_tracker& tracker) const;

    [[nodiscard]] const std::vector<passive_mob>& all() const noexcept { return mobs_; }
    [[nodiscard]] std::size_t size() const noexcept { return mobs_.size(); }
    [[nodiscard]] bool empty() const noexcept { return mobs_.empty(); }

private:
    rng::java_random rng_;
    std::int32_t next_id_{20000};
    std::vector<passive_mob> mobs_;
};

}  // namespace mc125::world
