#pragma once

#include <algorithm>
#include <cstdint>

namespace mc125::world {

// Fixed-timestep 20 TPS (50 ms/tick) accumulator matching vanilla MC 1.2.5 game loop.
class tick_clock {
public:
    static constexpr double ticks_per_second = 20.0;
    static constexpr double tick_duration_sec = 1.0 / ticks_per_second;
    static constexpr double max_frame_dt_sec = 0.25;
    static constexpr int max_ticks_per_frame = 5;

    tick_clock() noexcept = default;

    // Accumulates elapsed frame time and returns the number of whole ticks to execute.
    [[nodiscard]] int advance(double frame_dt_sec) noexcept {
        const double clamped = std::clamp(frame_dt_sec, 0.0, max_frame_dt_sec);
        accumulator_sec_ += clamped;
        int ticks = 0;
        while (accumulator_sec_ >= tick_duration_sec && ticks < max_ticks_per_frame) {
            accumulator_sec_ -= tick_duration_sec;
            ++ticks;
            ++total_ticks_;
        }
        return ticks;
    }

    // Interpolation factor in [0, 1) between the previous and next tick.
    [[nodiscard]] float partial_tick() const noexcept {
        return static_cast<float>(std::clamp(accumulator_sec_ / tick_duration_sec, 0.0, 1.0));
    }

    [[nodiscard]] std::int64_t total_ticks() const noexcept { return total_ticks_; }

    void reset() noexcept {
        accumulator_sec_ = 0.0;
        total_ticks_ = 0;
    }

private:
    double accumulator_sec_{0.0};
    std::int64_t total_ticks_{0};
};

}  // namespace mc125::world
