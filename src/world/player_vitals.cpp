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

void player_vitals::tick() noexcept {
    if (hurt_timer_ticks > 0) {
        --hurt_timer_ticks;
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

}  // namespace mc125::world
