#include "mc125/world/item_drops.h"

#include <algorithm>
#include <cmath>

namespace mc125::world {

namespace {

constexpr double k_gravity = 0.04;
constexpr double k_drag = 0.98;
constexpr double k_ground_friction = 0.588;
constexpr double k_drop_half_height = 0.125;

bool is_solid_at(const world_cache& world, double x, double y, double z) noexcept {
    const auto bx = static_cast<std::int32_t>(std::floor(x));
    const auto by = static_cast<std::int32_t>(std::floor(y));
    const auto bz = static_cast<std::int32_t>(std::floor(z));
    if (by < 0 || by >= 256) return false;
    const auto id = world.get_block_id(bx, by, bz);
    return id != 0U && id != 8U && id != 9U && id != 10U && id != 11U;
}

}  // namespace

std::int32_t item_drop_manager::spawn(double x, double y, double z,
                                      std::int16_t item_id, std::uint8_t count,
                                      std::int16_t damage) {
    if (item_id <= 0 || count == 0U) return -1;
    item_drop drop;
    drop.entity_id = next_id_++;
    drop.item_id = item_id;
    drop.count = count;
    drop.damage = damage;
    drop.x = x;
    drop.y = y;
    drop.z = z;
    drop.vy = 0.2;
    drop.age_ticks = 0;
    drop.pickup_delay_ticks = default_pickup_delay;
    drops_.push_back(drop);
    return drop.entity_id;
}

void item_drop_manager::tick(const world_cache& world) {
    for (auto& d : drops_) {
        ++d.age_ticks;
        if (d.pickup_delay_ticks > 0) {
            --d.pickup_delay_ticks;
        }

        d.vy -= k_gravity;
        const double next_x = d.x + d.vx;
        const double next_y = d.y + d.vy;
        const double next_z = d.z + d.vz;

        if (!is_solid_at(world, next_x, d.y, d.z)) {
            d.x = next_x;
        } else {
            d.vx = 0.0;
        }

        if (!is_solid_at(world, d.x, d.y, next_z)) {
            d.z = next_z;
        } else {
            d.vz = 0.0;
        }

        bool on_ground = false;
        if (d.vy < 0.0 && is_solid_at(world, d.x, next_y - k_drop_half_height, d.z)) {
            const auto floor_y = std::floor(next_y - k_drop_half_height) + 1.0;
            d.y = floor_y + k_drop_half_height;
            d.vy = 0.0;
            on_ground = true;
        } else if (d.vy > 0.0 && is_solid_at(world, d.x, next_y + k_drop_half_height, d.z)) {
            d.vy = 0.0;
        } else {
            d.y = next_y;
        }

        const double horiz_drag = on_ground ? k_ground_friction : k_drag;
        d.vx *= horiz_drag;
        d.vz *= horiz_drag;
        d.vy *= k_drag;
    }

    drops_.erase(std::remove_if(drops_.begin(), drops_.end(),
                                [](const item_drop& d) { return d.age_ticks >= max_age_ticks; }),
                 drops_.end());
}

std::size_t item_drop_manager::collect_near(double px, double py, double pz,
                                            double radius, hotbar& hb) {
    const double r2 = radius * radius;
    std::size_t collected = 0U;
    std::vector<item_drop> remaining;
    remaining.reserve(drops_.size());

    for (auto& d : drops_) {
        const double dx = d.x - px;
        const double dy = d.y - py;
        const double dz = d.z - pz;
        const double dist2 = dx * dx + dy * dy + dz * dz;
        if (d.pickup_delay_ticks == 0 && dist2 <= r2) {
            if (hb.add_item(d.item_id, d.count)) {
                ++collected;
                continue;
            }
        }
        remaining.push_back(d);
    }

    drops_ = std::move(remaining);
    return collected;
}

void item_drop_manager::sync_to_tracker(entity_tracker& tracker) const {
    tracker.clear();
    for (const auto& d : drops_) {
        tracked_entity te;
        te.entity_id = d.entity_id;
        te.kind = entity_kind::pickup;
        te.raw_x = static_cast<std::int32_t>(std::llround(d.x * 32.0));
        te.raw_y = static_cast<std::int32_t>(std::llround(d.y * 32.0));
        te.raw_z = static_cast<std::int32_t>(std::llround(d.z * 32.0));
        tracker.upsert(te);
    }
}

}  // namespace mc125::world
