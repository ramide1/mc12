#pragma once

#include <cstdint>

namespace mc125::world {

// Vanilla MC 1.2.5 weather state (0x46 reasons: 1 = begin rain, 2 = end rain).
struct weather_state {
    bool raining{false};
    float rain_strength{0.0F};  // [0, 1] smooth interpolation

    void apply_state_packet(std::int8_t reason) noexcept;
    void tick() noexcept;
    [[nodiscard]] float sky_darken_factor() const noexcept { return rain_strength * 0.35F; }
};

}  // namespace mc125::world
