#include "mc125/world/player_vitals.h"

#include <algorithm>
#include <cmath>

namespace mc125::world {

bool player_vitals::apply_damage(std::int16_t amount) noexcept {
    if (amount <= 0 || is_dead() || hurt_timer_ticks > 0) {
        return false;
    }
    health = static_cast<std::int16_t>(std::max(0, static_cast<int>(health) - static_cast<int>(amount)));
    hurt_timer_ticks = hurt_cooldown_ticks;
    return true;
}

std::int16_t player_vitals::update_fall(double dy, bool on_ground) noexcept {
    if (dy < 0.0) {
        fall_distance += static_cast<float>(-dy);
    }
    if (!on_ground) {
        return 0;
    }
    const float fell = fall_distance;
    fall_distance = 0.0F;
    exhaustion = 0.0F;
    regen_timer_ticks = 0;
    if (fell > 3.0F) {
        const auto dmg = static_cast<std::int16_t>(std::floor(fell - 3.0F));
        if (dmg > 0 && apply_damage(dmg)) {
            return dmg;
        }
    }
    return 0;
}

std::int16_t player_vitals::update_air(bool head_submerged) noexcept {
    if (!head_submerged) {
        air_ticks = max_air_ticks;
        return 0;
    }
    if (air_ticks > 0) {
        --air_ticks;
        return 0;
    }
    air_ticks = 20;  // vanilla MC 1.2.5 deals 2 damage every 20 ticks once depleted
    return apply_damage(2) ? std::int16_t{2} : std::int16_t{0};
}

void player_vitals::add_exhaustion(float amount) noexcept {
    if (amount <= 0.0F || is_dead()) return;
    exhaustion += amount;
    while (exhaustion >= 4.0F) {
        exhaustion -= 4.0F;
        if (saturation > 0.0F) {
            saturation = std::max(0.0F, saturation - 1.0F);
        } else if (food > 0) {
            --food;
        }
    }
}

void player_vitals::eat_food(std::int16_t food_points, float saturation_mod) noexcept {
    if (food_points <= 0 || is_dead()) return;
    food = static_cast<std::int16_t>(std::min<int>(max_food, food + food_points));
    saturation = std::min(static_cast<float>(food),
                          saturation + static_cast<float>(food_points) * saturation_mod * 2.0F);
}

void player_vitals::tick() noexcept {
    if (hurt_timer_ticks > 0) {
        --hurt_timer_ticks;
    }
    if (!is_dead() && food >= 18 && health < max_health) {
        ++regen_timer_ticks;
        if (regen_timer_ticks >= 80) {
            regen_timer_ticks = 0;
            ++health;
            add_exhaustion(3.0F);
        }
    } else {
        regen_timer_ticks = 0;
    }
}

void player_vitals::respawn() noexcept {
    health = max_health;
    food = max_food;
    saturation = 5.0F;
    air_ticks = max_air_ticks;
    hurt_timer_ticks = 0;
    fall_distance = 0.0F;
}

int armor_defense_points(std::int16_t item_id) noexcept {
    switch (item_id) {
        // Leather
        case 298: return 1;
        case 299: return 3;
        case 300: return 2;
        case 301: return 1;
        // Chainmail
        case 302: return 2;
        case 303: return 5;
        case 304: return 4;
        case 305: return 1;
        // Iron
        case 306: return 2;
        case 307: return 6;
        case 308: return 5;
        case 309: return 2;
        // Diamond
        case 310: return 3;
        case 311: return 8;
        case 312: return 6;
        case 313: return 3;
        // Gold
        case 314: return 2;
        case 315: return 5;
        case 316: return 3;
        case 317: return 1;
        default: return 0;
    }
}

std::int16_t compute_armor_damage(std::int16_t raw_damage, int defense_points) noexcept {
    if (raw_damage <= 0) {
        return 0;
    }
    const int capped = std::clamp(defense_points, 0, 20);
    const int kept_pct = 100 - (capped * 4);
    const int reduced = (static_cast<int>(raw_damage) * kept_pct + 50) / 100;
    return static_cast<std::int16_t>(std::max(1, reduced));
}

bool player_vitals::apply_armor_damage(std::int16_t raw_damage, int defense_points) noexcept {
    if (raw_damage <= 0 || is_dead() || hurt_timer_ticks > 0) {
        return false;
    }
    return apply_damage(compute_armor_damage(raw_damage, defense_points));
}

}  // namespace mc125::world
