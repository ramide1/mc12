#include "mc125/world/enchant_potion.h"

#include <algorithm>

namespace mc125::world {

float enchantment_mining_bonus(std::int16_t efficiency_level) noexcept {
    if (efficiency_level <= 0) {
        return 0.0F;
    }
    const float lvl = static_cast<float>(efficiency_level);
    return (lvl * lvl) + 1.0F;
}

int enchantment_damage_bonus(std::int16_t sharpness_level) noexcept {
    if (sharpness_level <= 0) {
        return 0;
    }
    // Average vanilla MC 1.2.5 Sharpness bonus (~2.75 per level -> integer approximation 2 * lvl).
    return static_cast<int>(sharpness_level) * 2;
}

bool should_consume_durability(std::int16_t unbreaking_level, rng::java_random& rng) noexcept {
    if (unbreaking_level <= 0) {
        return true;
    }
    return rng.next_int(static_cast<std::int32_t>(unbreaking_level) + 1) == 0;
}

void effect_tracker::apply(potion_effect_type type, std::int32_t duration_ticks,
                           std::int32_t amplifier) {
    if (duration_ticks <= 0) {
        return;
    }
    for (auto& e : effects_) {
        if (e.type == type) {
            if (amplifier >= e.amplifier) {
                e.amplifier = amplifier;
                e.duration_ticks = std::max(e.duration_ticks, duration_ticks);
            }
            return;
        }
    }
    effects_.push_back(active_effect{type, amplifier, duration_ticks});
}

bool effect_tracker::has_effect(potion_effect_type type) const noexcept {
    for (const auto& e : effects_) {
        if (e.type == type) {
            return true;
        }
    }
    return false;
}

int effect_tracker::amplifier_of(potion_effect_type type) const noexcept {
    for (const auto& e : effects_) {
        if (e.type == type) {
            return e.amplifier;
        }
    }
    return -1;
}

int effect_tracker::tick() {
    int health_delta = 0;
    for (auto it = effects_.begin(); it != effects_.end();) {
        if (it->type == potion_effect_type::regeneration) {
            const int interval = std::max(1, 25 >> std::clamp(it->amplifier, 0, 4));
            if (it->duration_ticks % interval == 0) {
                ++health_delta;
            }
        } else if (it->type == potion_effect_type::poison) {
            const int interval = std::max(1, 25 >> std::clamp(it->amplifier, 0, 4));
            if (it->duration_ticks % interval == 0) {
                --health_delta;
            }
        }
        --it->duration_ticks;
        if (it->duration_ticks <= 0) {
            it = effects_.erase(it);
        } else {
            ++it;
        }
    }
    return health_delta;
}

float effect_tracker::speed_multiplier() const noexcept {
    float mult = 1.0F;
    for (const auto& e : effects_) {
        if (e.type == potion_effect_type::speed) {
            mult *= (1.0F + 0.2F * static_cast<float>(e.amplifier + 1));
        } else if (e.type == potion_effect_type::slowness) {
            mult *= std::max(0.1F, 1.0F - 0.15F * static_cast<float>(e.amplifier + 1));
        }
    }
    return mult;
}

int effect_tracker::melee_damage_bonus() const noexcept {
    const int amp = amplifier_of(potion_effect_type::strength);
    if (amp < 0) {
        return 0;
    }
    return 3 * (amp + 1);
}

}  // namespace mc125::world
