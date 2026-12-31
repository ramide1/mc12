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


int count_bookshelves(const world_cache& world,
                      std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
    int count = 0;
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dz == 0) continue;
            if (world.get_block_id(x + dx, y, z + dz) != 0U ||
                world.get_block_id(x + dx, y + 1, z + dz) != 0U) {
                continue;
            }
            if (world.get_block_id(x + dx * 2, y, z + dz * 2) == 47U) ++count;
            if (world.get_block_id(x + dx * 2, y + 1, z + dz * 2) == 47U) ++count;
            if (dx != 0 && dz != 0) {
                if (world.get_block_id(x + dx * 2, y, z + dz) == 47U) ++count;
                if (world.get_block_id(x + dx * 2, y + 1, z + dz) == 47U) ++count;
                if (world.get_block_id(x + dx, y, z + dz * 2) == 47U) ++count;
                if (world.get_block_id(x + dx, y + 1, z + dz * 2) == 47U) ++count;
            }
        }
    }
    return std::min(count, 30);
}

std::array<int, 3> compute_enchanting_levels(rng::java_random& rng,
                                             int bookshelf_count) noexcept {
    const int capped = std::clamp(bookshelf_count, 0, 30);
    const int base = rng.next_int(8) + 1 + (capped >> 1) + rng.next_int(capped + 1);
    return {
        std::max(1, base / 3),
        std::max(1, (base * 2) / 3 + 1),
        std::max(1, std::max(base, capped * 2))
    };
}

enchantment_entry roll_enchantment(rng::java_random& rng, int level, bool is_weapon) noexcept {
    const int clamped = std::clamp(level, 1, 50);
    const std::int16_t tier = static_cast<std::int16_t>(std::clamp(1 + clamped / 10, 1, 5));
    const int pick = rng.next_int(3);
    if (is_weapon) {
        if (pick == 0) return {enchantment_id::sharpness, tier};
        if (pick == 1) return {enchantment_id::power, tier};
        return {enchantment_id::unbreaking, static_cast<std::int16_t>(std::min<int>(tier, 3))};
    }
    if (pick == 0) return {enchantment_id::efficiency, tier};
    if (pick == 1) return {enchantment_id::fortune, static_cast<std::int16_t>(std::min<int>(tier, 3))};
    return {enchantment_id::unbreaking, static_cast<std::int16_t>(std::min<int>(tier, 3))};
}

std::int16_t brew_potion_result(std::int16_t bottle_damage,
                                std::int16_t ingredient_id) noexcept {
    if (bottle_damage < 0) return -1;
    // Gunpowder turns any drinkable potion into a splash potion (bit 0x4000).
    if (ingredient_id == 289) {
        if ((bottle_damage & 0x4000) == 0 && bottle_damage > 0) {
            return static_cast<std::int16_t>(bottle_damage | 0x4000);
        }
        return -1;
    }
    // Water bottle (0) + Nether wart (372) -> Awkward potion (16)
    if (bottle_damage == 0 && ingredient_id == 372) return 16;
    // Awkward potion (16) base recipes
    if (bottle_damage == 16) {
        switch (ingredient_id) {
            case 370: return 8193;  // ghast tear -> regeneration
            case 353: return 8194;  // sugar -> swiftness
            case 378: return 8195;  // magma cream -> fire resistance
            case 375: return 8196;  // spider eye -> poison
            case 382: return 8197;  // glistering melon -> healing
            case 377: return 8201;  // blaze powder -> strength
            default:  return -1;
        }
    }
    // Fermented spider eye (376) -> weakness / harming
    if (ingredient_id == 376) {
        if (bottle_damage == 0) return 8200;     // weakness
        if (bottle_damage == 8197) return 8204;  // harming
        if (bottle_damage == 8194) return 8202;  // slowness
    }
    // Redstone (331) extends duration (bit 0x40), Glowstone (348) boosts level (bit 0x20)
    if (ingredient_id == 331 && bottle_damage >= 8192 && (bottle_damage & 0x40) == 0) {
        return static_cast<std::int16_t>(bottle_damage | 0x40);
    }
    if (ingredient_id == 348 && bottle_damage >= 8192 && (bottle_damage & 0x20) == 0) {
        return static_cast<std::int16_t>(bottle_damage | 0x20);
    }
    return -1;
}

bool brewing_stand_state::can_brew() const noexcept {
    if (ingredient_id < 0) return false;
    for (const auto dmg : bottle_damage) {
        if (brew_potion_result(dmg, ingredient_id) >= 0) {
            return true;
        }
    }
    return false;
}

bool brewing_stand_state::tick() noexcept {
    if (!can_brew()) {
        brew_time = 0;
        return false;
    }
    if (brew_time <= 0) {
        brew_time = 400;
        return false;
    }
    --brew_time;
    if (brew_time == 0) {
        for (auto& dmg : bottle_damage) {
            const auto next = brew_potion_result(dmg, ingredient_id);
            if (next >= 0) {
                dmg = next;
            }
        }
        ingredient_id = -1;
        return true;
    }
    return false;
}

}  // namespace mc125::world
