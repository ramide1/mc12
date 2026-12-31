#pragma once

#include "mc125/rng/java_random.h"
#include "mc125/world/chunk.h"

#include <array>

#include <cstdint>
#include <vector>

namespace mc125::world {

// Vanilla MC 1.2.5 enchantment IDs.
enum class enchantment_id : std::int16_t {
    protection = 0,
    fire_protection = 1,
    feather_falling = 2,
    blast_protection = 3,
    projectile_protection = 4,
    respiration = 5,
    aqua_affinity = 6,
    sharpness = 16,
    smite = 17,
    bane_of_arthropods = 18,
    knockback = 19,
    fire_aspect = 20,
    looting = 21,
    efficiency = 32,
    silk_touch = 33,
    unbreaking = 34,
    fortune = 35,
    power = 48,
    punch = 49,
    flame = 50,
    infinity = 51,
};

struct enchantment_entry {
    enchantment_id id{enchantment_id::protection};
    std::int16_t level{1};
};

// Vanilla MC 1.2.5 bonus helpers.
[[nodiscard]] float enchantment_mining_bonus(std::int16_t efficiency_level) noexcept;
[[nodiscard]] int enchantment_damage_bonus(std::int16_t sharpness_level) noexcept;
[[nodiscard]] bool should_consume_durability(std::int16_t unbreaking_level,
                                             rng::java_random& rng) noexcept;

// Vanilla MC 1.2.5 potion status effect IDs.
enum class potion_effect_type : std::uint8_t {
    speed = 1,
    slowness = 2,
    haste = 3,
    mining_fatigue = 4,
    strength = 5,
    instant_health = 6,
    instant_damage = 7,
    jump_boost = 8,
    nausea = 9,
    regeneration = 10,
    resistance = 11,
    fire_resistance = 12,
    water_breathing = 13,
    invisibility = 14,
    blindness = 15,
    night_vision = 16,
    hunger = 17,
    weakness = 18,
    poison = 19,
};

struct active_effect {
    potion_effect_type type{potion_effect_type::speed};
    std::int32_t amplifier{0};       // 0 = level I, 1 = level II, ...
    std::int32_t duration_ticks{0};  // ticks remaining
};

class effect_tracker {
public:
    void apply(potion_effect_type type, std::int32_t duration_ticks, std::int32_t amplifier = 0);
    void clear() noexcept { effects_.clear(); }
    [[nodiscard]] bool has_effect(potion_effect_type type) const noexcept;
    [[nodiscard]] int amplifier_of(potion_effect_type type) const noexcept;

    // Ticks all active effects, removing expired ones.
    // Returns net health delta (+1 for regen, -1 for poison when interval triggers).
    int tick();

    [[nodiscard]] float speed_multiplier() const noexcept;
    [[nodiscard]] int melee_damage_bonus() const noexcept;
    [[nodiscard]] const std::vector<active_effect>& active() const noexcept { return effects_; }

private:
    std::vector<active_effect> effects_;
};


// Enchanting table (116) logic: count bookshelves (47) around (x, y, z) capped at 30 in MC 1.2.5.
[[nodiscard]] int count_bookshelves(const world_cache& world,
                                    std::int32_t x, std::int32_t y, std::int32_t z) noexcept;

// Computes 3 deterministic enchantment level options (slots 0..2) from bookshelf power.
[[nodiscard]] std::array<int, 3> compute_enchanting_levels(rng::java_random& rng,
                                                           int bookshelf_count) noexcept;

// Deterministically rolls an enchantment entry for the chosen slot level.
[[nodiscard]] enchantment_entry roll_enchantment(rng::java_random& rng, int level,
                                                 bool is_weapon) noexcept;

// Brewing stand (117) state: 3 potion bottle slots + 1 ingredient slot.
// Potion metadata bits mirror vanilla MC 1.2.5 (0x4000 = splash).
struct brewing_stand_state {
    std::int16_t ingredient_id{-1};
    std::array<std::int16_t, 3> bottle_damage{-1, -1, -1};  // -1 = empty, >=0 = potion item damage
    int brew_time{0};  // 400 -> 0 ticks

    [[nodiscard]] bool can_brew() const noexcept;
    // Advances brewing by 1 tick; returns true when potions finish transforming.
    bool tick() noexcept;
};

// Computes resulting potion damage value for a given base bottle damage and ingredient item ID.
// Returns -1 if no recipe matches.
[[nodiscard]] std::int16_t brew_potion_result(std::int16_t bottle_damage,
                                              std::int16_t ingredient_id) noexcept;

}  // namespace mc125::world
