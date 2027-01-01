#include "mc125/world/projectiles.h"

#include <algorithm>
#include <cmath>

namespace mc125::world {

namespace {

constexpr double k_arrow_gravity = 0.05;
constexpr double k_arrow_drag = 0.99;
constexpr double k_mob_hit_radius = 0.8;

bool is_solid_block(const world_cache& world, double x, double y, double z) noexcept {
    const auto bx = static_cast<std::int32_t>(std::floor(x));
    const auto by = static_cast<std::int32_t>(std::floor(y));
    const auto bz = static_cast<std::int32_t>(std::floor(z));
    if (by < 0 || by >= 256) return false;
    const auto id = world.get_block_id(bx, by, bz);
    return id != 0U && id != 8U && id != 9U && id != 10U && id != 11U;
}

}  // namespace

std::int32_t projectile_manager::spawn_arrow(double x, double y, double z,
                                             double vx, double vy, double vz,
                                             std::int16_t damage) {
    projectile p;
    p.entity_id = next_id_++;
    p.x = x;
    p.y = y;
    p.z = z;
    p.vx = vx;
    p.vy = vy;
    p.vz = vz;
    p.damage = damage;
    projectiles_.push_back(p);
    return p.entity_id;
}

std::int32_t projectile_manager::spawn_throwable(projectile_kind kind,
                                                 double x, double y, double z,
                                                 double vx, double vy, double vz) {
    projectile p;
    p.kind = kind;
    p.entity_id = next_id_++;
    p.x = x;
    p.y = y;
    p.z = z;
    p.vx = vx;
    p.vy = vy;
    p.vz = vz;
    p.damage = 0;
    projectiles_.push_back(p);
    return p.entity_id;
}

std::size_t projectile_manager::tick(const world_cache& world, mob_manager& mobs) {
    std::size_t hits = 0U;
    std::vector<projectile> remaining;
    remaining.reserve(projectiles_.size());

    for (auto& p : projectiles_) {
        ++p.age_ticks;
        if (p.age_ticks >= max_age_ticks) {
            continue;
        }
        if (p.in_ground) {
            remaining.push_back(p);
            continue;
        }

        const double nx = p.x + p.vx;
        const double ny = p.y + p.vy;
        const double nz = p.z + p.vz;

        if (is_solid_block(world, nx, ny, nz)) {
            p.in_ground = true;
            p.vx = 0.0;
            p.vy = 0.0;
            p.vz = 0.0;
            remaining.push_back(p);
            continue;
        }

        p.x = nx;
        p.y = ny;
        p.z = nz;
        p.vx *= k_arrow_drag;
        p.vy = (p.vy * k_arrow_drag) - k_arrow_gravity;
        p.vz *= k_arrow_drag;

        bool hit_mob = false;
        const double r2 = k_mob_hit_radius * k_mob_hit_radius;
        for (const auto& m : mobs.all()) {
            const double dx = p.x - m.x;
            const double dy = p.y - (m.y + 0.5);
            const double dz = p.z - m.z;
            if (dx * dx + dy * dy + dz * dz <= r2) {
                (void)mobs.damage(m.entity_id, p.damage);
                ++hits;
                hit_mob = true;
                break;
            }
        }
        if (!hit_mob) {
            remaining.push_back(p);
        }
    }

    projectiles_ = std::move(remaining);
    return hits;
}

std::int16_t projectile_manager::check_player_hit(double px, double py, double pz, double radius) {
    std::int16_t total_dmg = 0;
    const double r_sq = radius * radius;
    const double target_y = py + 0.9;
    std::vector<projectile> kept;
    kept.reserve(projectiles_.size());
    for (const auto& p : projectiles_) {
        if (!p.in_ground && p.kind == projectile_kind::arrow && p.age_ticks >= 3) {
            const double dx = p.x - px;
            const double dy = p.y - target_y;
            const double dz = p.z - pz;
            if ((dx * dx + dy * dy + dz * dz) <= r_sq) {
                total_dmg = static_cast<std::int16_t>(total_dmg + p.damage);
                continue;
            }
        }
        kept.push_back(p);
    }
    projectiles_.swap(kept);
    return total_dmg;
}

}  // namespace mc125::world
