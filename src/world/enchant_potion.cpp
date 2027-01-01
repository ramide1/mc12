#include "mc125/world/enchant_potion.h"

#include <algorithm>
#include <array>

namespace mc125::world {

namespace {

constexpr std::array<enchantment_info, 21> k_enchantments{{
    {enchantment_id::protection,            4, 10, enchantment_target::armor},
    {enchantment_id::fire_protection,       4,  5, enchantment_target::armor},
    {enchantment_id::feather_falling,       4,  5, enchantment_target::armor_feet},
    {enchantment_id::blast_protection,      4,  2, enchantment_target::armor},
    {enchantment_id::projectile_protection, 4,  5, enchantment_target::armor},
    {enchantment_id::respiration,           3,  2, enchantment_target::armor_head},
    {enchantment_id::aqua_affinity,         1,  2, enchantment_target::armor_head},
    {enchantment_id::sharpness,             5, 10, enchantment_target::weapon},
    {enchantment_id::smite,                 5,  5, enchantment_target::weapon},
    {enchantment_id::bane_of_arthropods,    5,  5, enchantment_target::weapon},
    {enchantment_id::knockback,             2,  5, enchantment_target::weapon},
    {enchantment_id::fire_aspect,           2,  2, enchantment_target::weapon},
    {enchantment_id::looting,               3,  2, enchantment_target::weapon},
    {enchantment_id::efficiency,            5, 10, enchantment_target::tool},
    {enchantment_id::silk_touch,            1,  1, enchantment_target::tool},
    {enchantment_id::unbreaking,            3,  5, enchantment_target::tool},
    {enchantment_id::fortune,               3,  2, enchantment_target::tool},
    {enchantment_id::power,                 5, 10, enchantment_target::bow},
    {enchantment_id::punch,                 2,  2, enchantment_target::bow},
    {enchantment_id::flame,                 1,  2, enchantment_target::bow},
    {enchantment_id::infinity,              1,  1, enchantment_target::bow},
}};

constexpr std::array<potion_info, 19> k_potions{{
    {potion_effect_type::speed,           false, false, 0x7CAFC6U, 1.0F},
    {potion_effect_type::slowness,        true,  false, 0x5A6C81U, 1.0F},
    {potion_effect_type::haste,           false, false, 0xD9C043U, 1.5F},
    {potion_effect_type::mining_fatigue,  true,  false, 0x4A4217U, 1.0F},
    {potion_effect_type::strength,        false, false, 0x932423U, 1.0F},
    {potion_effect_type::instant_health,  false, true,  0xF82423U, 1.0F},
    {potion_effect_type::instant_damage,  true,  true,  0x430A09U, 1.0F},
    {potion_effect_type::jump_boost,      false, false, 0x786297U, 1.0F},
    {potion_effect_type::nausea,          true,  false, 0x551D4AU, 0.25F},
    {potion_effect_type::regeneration,    false, false, 0xCD5CABU, 0.25F},
    {potion_effect_type::resistance,      false, false, 0x99453AU, 1.0F},
    {potion_effect_type::fire_resistance, false, false, 0xE49A3AU, 1.0F},
    {potion_effect_type::water_breathing, false, false, 0x2E5299U, 1.0F},
    {potion_effect_type::invisibility,    false, false, 0x7F8392U, 1.0F},
    {potion_effect_type::blindness,       true,  false, 0x1F1F23U, 0.25F},
    {potion_effect_type::night_vision,    false, false, 0x1F1FA1U, 1.0F},
    {potion_effect_type::hunger,          true,  false, 0x587653U, 1.0F},
    {potion_effect_type::weakness,        true,  false, 0x484D48U, 1.0F},
    {potion_effect_type::poison,          true,  false, 0x4E9331U, 0.25F},
}};

int protection_type_modifier(enchantment_id id, int level, damage_kind kind) noexcept {
    if (level <= 0) {
        return 0;
    }
    const int factor = (6 + level * level) / 3;
    switch (id) {
        case enchantment_id::protection:
            return std::max(0, (factor * 3) / 4);
        case enchantment_id::fire_protection:
            return kind == damage_kind::fire ? (factor * 5) / 4 : 0;
        case enchantment_id::feather_falling:
            return kind == damage_kind::fall ? (factor * 5) / 2 : 0;
        case enchantment_id::blast_protection:
            return kind == damage_kind::explosion ? (factor * 3) / 2 : 0;
        case enchantment_id::projectile_protection:
            return kind == damage_kind::projectile ? (factor * 3) / 2 : 0;
        default:
            return 0;
    }
}

}  // namespace

const enchantment_info& get_enchantment_info(enchantment_id id) noexcept {
    for (const auto& info : k_enchantments) {
        if (info.id == id) {
            return info;
        }
    }
    return k_enchantments[0];
}

bool is_valid_enchantment_id(std::int16_t raw_id) noexcept {
    for (const auto& info : k_enchantments) {
        if (static_cast<std::int16_t>(info.id) == raw_id) {
            return true;
        }
    }
    return false;
}

int enchantment_level_of(const std::vector<enchantment_entry>& entries,
                         enchantment_id id) noexcept {
    int best = 0;
    for (const auto& e : entries) {
        if (e.id == id && e.level > best) {
            best = e.level;
        }
    }
    return best;
}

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
    return static_cast<int>(sharpness_level) * 2;
}

int enchantment_melee_damage_bonus(const std::vector<enchantment_entry>& entries,
                                   mob_target_kind target) noexcept {
    int total = 0;
    for (const auto& e : entries) {
        if (e.level <= 0) {
            continue;
        }
        if (e.id == enchantment_id::sharpness) {
            total += enchantment_damage_bonus(e.level);
        } else if (e.id == enchantment_id::smite && target == mob_target_kind::undead) {
            total += static_cast<int>(e.level) * 3;
        } else if (e.id == enchantment_id::bane_of_arthropods &&
                   target == mob_target_kind::arthropod) {
            total += static_cast<int>(e.level) * 3;
        }
    }
    return total;
}

int enchantment_protection_epf(const std::vector<enchantment_entry>& entries,
                               damage_kind kind) noexcept {
    int epf = 0;
    for (const auto& e : entries) {
        epf += protection_type_modifier(e.id, e.level, kind);
    }
    return std::min(epf, 25);
}

float enchantment_damage_reduction_factor(const std::vector<enchantment_entry>& entries,
                                          damage_kind kind) noexcept {
    const int epf = std::min(enchantment_protection_epf(entries, kind), 20);
    return 1.0F - (static_cast<float>(epf) * 0.04F);
}

bool should_consume_air(std::int16_t respiration_level, rng::java_random& rng) noexcept {
    if (respiration_level <= 0) {
        return true;
    }
    return rng.next_int(static_cast<std::int32_t>(respiration_level) + 1) == 0;
}

float aqua_affinity_mining_multiplier(std::int16_t aqua_affinity_level) noexcept {
    return aqua_affinity_level > 0 ? 1.0F : 0.2F;
}

int knockback_bonus(std::int16_t knockback_level) noexcept {
    return knockback_level > 0 ? static_cast<int>(knockback_level) : 0;
}

int fire_aspect_burn_seconds(std::int16_t fire_aspect_level) noexcept {
    return fire_aspect_level > 0 ? static_cast<int>(fire_aspect_level) * 4 : 0;
}

int looting_bonus_drops(std::int16_t looting_level, rng::java_random& rng) noexcept {
    if (looting_level <= 0) {
        return 0;
    }
    return rng.next_int(static_cast<std::int32_t>(looting_level) + 1);
}

bool has_silk_touch(const std::vector<enchantment_entry>& entries) noexcept {
    return enchantment_level_of(entries, enchantment_id::silk_touch) > 0;
}

bool should_consume_durability(std::int16_t unbreaking_level, rng::java_random& rng) noexcept {
    if (unbreaking_level <= 0) {
        return true;
    }
    return rng.next_int(static_cast<std::int32_t>(unbreaking_level) + 1) == 0;
}

int fortune_bonus_drops(std::int16_t fortune_level, rng::java_random& rng) noexcept {
    if (fortune_level <= 0) {
        return 0;
    }
    const int roll = rng.next_int(static_cast<std::int32_t>(fortune_level) + 2) - 1;
    return std::max(0, roll);
}

float power_arrow_damage_bonus(std::int16_t power_level) noexcept {
    if (power_level <= 0) {
        return 0.0F;
    }
    return static_cast<float>(power_level) * 0.5F + 0.5F;
}

int punch_arrow_knockback(std::int16_t punch_level) noexcept {
    return punch_level > 0 ? static_cast<int>(punch_level) : 0;
}

int flame_arrow_burn_seconds(std::int16_t flame_level) noexcept {
    return flame_level > 0 ? 5 : 0;
}

bool bow_consumes_arrow(std::int16_t infinity_level) noexcept {
    return infinity_level <= 0;
}

const potion_info& get_potion_info(potion_effect_type type) noexcept {
    for (const auto& info : k_potions) {
        if (info.type == type) {
            return info;
        }
    }
    return k_potions[0];
}

bool is_valid_potion_id(std::uint8_t raw_id) noexcept {
    for (const auto& info : k_potions) {
        if (static_cast<std::uint8_t>(info.type) == raw_id) {
            return true;
        }
    }
    return false;
}

int instant_potion_health_delta(potion_effect_type type, std::int32_t amplifier) noexcept {
    const int shift = std::clamp(amplifier, 0, 4);
    if (type == potion_effect_type::instant_health) {
        return 6 << shift;
    }
    if (type == potion_effect_type::instant_damage) {
        return -(6 << shift);
    }
    return 0;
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

float effect_tracker::mining_speed_multiplier() const noexcept {
    float mult = 1.0F;
    const int haste = amplifier_of(potion_effect_type::haste);
    if (haste >= 0) {
        mult *= 1.0F + 0.2F * static_cast<float>(haste + 1);
    }
    const int fatigue = amplifier_of(potion_effect_type::mining_fatigue);
    if (fatigue >= 0) {
        mult *= std::max(0.1F, 1.0F - 0.2F * static_cast<float>(fatigue + 1));
    }
    return mult;
}

int effect_tracker::melee_damage_bonus() const noexcept {
    int delta = 0;
    const int strength = amplifier_of(potion_effect_type::strength);
    if (strength >= 0) {
        delta += 3 * (strength + 1);
    }
    const int weakness = amplifier_of(potion_effect_type::weakness);
    if (weakness >= 0) {
        delta -= 2 * (weakness + 1);
    }
    return delta;
}

float effect_tracker::jump_boost_bonus() const noexcept {
    const int amp = amplifier_of(potion_effect_type::jump_boost);
    return amp >= 0 ? 0.1F * static_cast<float>(amp + 1) : 0.0F;
}

float effect_tracker::damage_reduction_multiplier() const noexcept {
    const int amp = amplifier_of(potion_effect_type::resistance);
    if (amp < 0) {
        return 1.0F;
    }
    return std::max(0.0F, 1.0F - 0.2F * static_cast<float>(amp + 1));
}

float effect_tracker::hunger_exhaustion_per_tick() const noexcept {
    const int amp = amplifier_of(potion_effect_type::hunger);
    return amp >= 0 ? 0.025F * static_cast<float>(amp + 1) : 0.0F;
}

bool effect_tracker::is_fire_immune() const noexcept {
    return has_effect(potion_effect_type::fire_resistance);
}

bool effect_tracker::can_breathe_underwater() const noexcept {
    return has_effect(potion_effect_type::water_breathing);
}

bool effect_tracker::is_invisible() const noexcept {
    return has_effect(potion_effect_type::invisibility);
}

bool effect_tracker::is_blind() const noexcept {
    return has_effect(potion_effect_type::blindness);
}

bool effect_tracker::has_night_vision() const noexcept {
    return has_effect(potion_effect_type::night_vision);
}

bool effect_tracker::has_nausea() const noexcept {
    return has_effect(potion_effect_type::nausea);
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
    const int raw_tier = 1 + clamped / 10;
    const std::array<enchantment_id, 3> weapon_pool{
        enchantment_id::sharpness,
        enchantment_id::power,
        enchantment_id::unbreaking,
    };
    const std::array<enchantment_id, 3> tool_pool{
        enchantment_id::efficiency,
        enchantment_id::fortune,
        enchantment_id::unbreaking,
    };
    const int pick = rng.next_int(3);
    const enchantment_id id = is_weapon
                                  ? weapon_pool[static_cast<std::size_t>(pick)]
                                  : tool_pool[static_cast<std::size_t>(pick)];
    const auto& info = get_enchantment_info(id);
    const std::int16_t tier = static_cast<std::int16_t>(
        std::clamp<int>(raw_tier, 1, static_cast<int>(info.max_level)));
    return {id, tier};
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
    // Fermented spider eye (376) -> weakness / harming / slowness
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
