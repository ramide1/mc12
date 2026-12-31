#include "mc125/world/weather.h"

#include <algorithm>

namespace mc125::world {

void weather_state::apply_state_packet(std::int8_t reason) noexcept {
    if (reason == 1) {
        raining = true;
    } else if (reason == 2) {
        raining = false;
    }
}

void weather_state::tick() noexcept {
    constexpr float k_step = 0.01F;
    if (raining) {
        rain_strength = std::min(1.0F, rain_strength + k_step);
    } else {
        rain_strength = std::max(0.0F, rain_strength - k_step);
    }
}

}  // namespace mc125::world
