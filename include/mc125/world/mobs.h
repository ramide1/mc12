#pragma once

#include "mc125/rng/java_random.h"
#include "mc125/world/chunk.h"
#include "mc125/world/entity_tracker.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace mc125::world {

enum class mob_type : std::uint8_t {
    creeper = 50,
    skeleton = 51,
    spider = 52,
    giant = 53,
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
    mooshroom = 96,
    snow_golem = 97,
    ocelot = 98,
    iron_golem = 99,
    villager = 120,
};

[[nodiscard]] constexpr bool is_hostile_mob(mob_type type) noexcept {
    return type == mob_type::creeper || type == mob_type::skeleton ||
           type == mob_type::spider || type == mob_type::giant ||
           type == mob_type::zombie ||
           type == mob_type::slime || type == mob_type::ghast ||
           type == mob_type::enderman || type == mob_type::cave_spider ||
           type == mob_type::silverfish || type == mob_type::blaze ||
           type == mob_type::magma_cube || type == mob_type::ender_dragon;
}

struct mob_drop_item {
    std::int16_t item_id{0};
    std::uint8_t count{1};
};

[[nodiscard]] constexpr bool burns_in_sunlight(mob_type type) noexcept {
    return type == mob_type::zombie || type == mob_type::skeleton;
}

[[nodiscard]] int mob_xp_drop(mob_type type) noexcept;
[[nodiscard]] std::vector<mob_drop_item> mob_loot_drops(mob_type type);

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
    // Removes mobs farther than max_dist blocks from player position (vanilla MC 1.2.5: 128).
    std::size_t despawn_far_mobs(double px, double py, double pz, double max_dist = 128.0);
    // Applies daytime sunlight burn damage to exposed zombies and skeletons.
    std::size_t apply_sunlight_burn(const world_cache& world, std::int64_t world_time);
    // Spawns hostile or passive mobs around the player respecting light rules and caps.
    std::size_t try_natural_spawn(const world_cache& world, double px, double py, double pz,
                                  std::int64_t world_time,
                                  std::size_t max_hostile = 24U,
                                  std::size_t max_passive = 12U);
    [[nodiscard]] std::vector<std::array<double, 3>> drain_explosions();
    [[nodiscard]] std::vector<std::array<double, 6>> drain_arrows();
    void sync_to_tracker(entity_tracker& tracker) const;

    [[nodiscard]] const std::vector<passive_mob>& all() const noexcept { return mobs_; }
    [[nodiscard]] std::size_t size() const noexcept { return mobs_.size(); }
    [[nodiscard]] bool empty() const noexcept { return mobs_.empty(); }

private:
    rng::java_random rng_;
    std::int32_t next_id_{20000};
    std::vector<passive_mob> mobs_;
    std::vector<std::array<double, 3>> pending_explosions_;
    std::vector<std::array<double, 6>> pending_arrows_;
};

}  // namespace mc125::world
