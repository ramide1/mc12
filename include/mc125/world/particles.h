#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace mc125::world {

enum class particle_kind : std::uint8_t {
    block_debris = 0,
    smoke = 1,
    flame = 2,
    splash = 3,
};

struct particle {
    particle_kind kind{particle_kind::block_debris};
    double x{0.0};
    double y{0.0};
    double z{0.0};
    double vx{0.0};
    double vy{0.0};
    double vz{0.0};
    int age_ticks{0};
    int max_age_ticks{20};
};

// Lightweight headless-safe particle system for block debris, smoke, flame, and splash.
class particle_manager {
public:
    static constexpr std::size_t max_particles = 512U;

    void spawn(particle_kind kind, double x, double y, double z,
               double vx, double vy, double vz, int max_age_ticks = 20);
    void spawn_block_burst(double x, double y, double z, std::size_t count = 8U);
    void tick();

    [[nodiscard]] const std::vector<particle>& all() const noexcept { return particles_; }
    [[nodiscard]] std::size_t size() const noexcept { return particles_.size(); }
    [[nodiscard]] bool empty() const noexcept { return particles_.empty(); }

private:
    std::vector<particle> particles_;
};

}  // namespace mc125::world
