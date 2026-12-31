#include "mc125/world/particles.h"

#include <algorithm>
#include <cmath>

namespace mc125::world {

void particle_manager::spawn(particle_kind kind, double x, double y, double z,
                             double vx, double vy, double vz, int max_age_ticks) {
    if (particles_.size() >= max_particles || max_age_ticks <= 0) {
        return;
    }
    particles_.push_back(particle{kind, x, y, z, vx, vy, vz, 0, max_age_ticks});
}

void particle_manager::spawn_block_burst(double x, double y, double z, std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        const double angle = static_cast<double>(i) * (6.283185307179586 / static_cast<double>(count));
        const double vx = std::cos(angle) * 0.12;
        const double vz = std::sin(angle) * 0.12;
        spawn(particle_kind::block_debris, x, y, z, vx, 0.15, vz, 16);
    }
}

void particle_manager::tick() {
    for (auto& p : particles_) {
        ++p.age_ticks;
        if (p.kind == particle_kind::block_debris || p.kind == particle_kind::splash) {
            p.vy -= 0.04;
        } else if (p.kind == particle_kind::smoke) {
            p.vy += 0.004;
        }
        p.x += p.vx;
        p.y += p.vy;
        p.z += p.vz;
        p.vx *= 0.96;
        p.vy *= 0.96;
        p.vz *= 0.96;
    }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(),
                                    [](const particle& p) { return p.age_ticks >= p.max_age_ticks; }),
                     particles_.end());
}

}  // namespace mc125::world
