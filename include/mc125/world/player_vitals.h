#pragma once

#include <cstdint>

namespace mc125::world {

// Vanilla MC 1.2.5 player survival vitals: health, food, air, fall distance, respawn.
struct player_vitals {
    static constexpr std::int16_t max_health = 20;
    static constexpr std::int16_t max_food = 20;
    static constexpr int max_air_ticks = 300;
    static constexpr int hurt_cooldown_ticks = 10;

    std::int16_t health{max_health};
    std::int16_t food{max_food};
    float saturation{5.0F};
    int air_ticks{max_air_ticks};
    int hurt_timer_ticks{0};
    float fall_distance{0.0F};
    float exhaustion{0.0F};
    int regen_timer_ticks{0};

    [[nodiscard]] bool is_dead() const noexcept { return health <= 0; }

    // Applies damage if not invulnerable from hurt cooldown. Returns true if damage applied.
    bool apply_damage(std::int16_t amount) noexcept;

    // Tracks vertical fall distance; applies vanilla fall damage on landing (>3 blocks).
    // Returns damage dealt on landing (0 if none).
    std::int16_t update_fall(double dy, bool on_ground) noexcept;

    // Updates drowning air counter when head is submerged.
    // Returns drowning damage dealt this tick (0 if none).
    std::int16_t update_air(bool head_submerged) noexcept;

    // Ticks cooldowns (call once per game tick at 20 TPS).
    void add_exhaustion(float amount) noexcept;
    void eat_food(std::int16_t food_points, float saturation_mod) noexcept;
    void tick() noexcept;

    // Applies damage reduced by vanilla MC 1.2.5 armor defense points (4% per point, max 20 = 80%).
    bool apply_armor_damage(std::int16_t raw_damage, int defense_points) noexcept;

    // Restores full health, food, saturation, air, and clears fall state.
    void respawn() noexcept;
};

// Returns vanilla MC 1.2.5 armor defense points for an armor item ID (0 if not armor).
[[nodiscard]] int armor_defense_points(std::int16_t item_id) noexcept;

// Computes damage after vanilla armor reduction (4% per defense point, capped at 20 points).
[[nodiscard]] std::int16_t compute_armor_damage(std::int16_t raw_damage, int defense_points) noexcept;

}  // namespace mc125::world
