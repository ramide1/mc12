#pragma once

#include "mc125/rng/java_random.h"

#include <cstdint>
#include <vector>

namespace mc125::world {

// Vanilla MC 1.2.5 enchantment IDs.
enum class enchantment_id : std::int16_t {
    protection = 0,
    sharpness = 16,
    efficiency = 32,
    silk_touch = 33,
    unbreaking = 34,
    fortune = 35,
    power = 48,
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
    strength = 5,
    regeneration = 10,
    fire_resistance = 12,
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

}  // namespace mc125::world
