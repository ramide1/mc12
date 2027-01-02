#include "mc125/world/mobs.h"

#include <algorithm>
#include <cmath>

namespace mc125::world {

namespace {

constexpr double k_pi = 3.14159265358979323846;
constexpr double k_gravity = 0.08;
constexpr double k_wander_speed = 0.05;

bool is_solid_block(const world_cache& world, double x, double y, double z) noexcept {
    const auto bx = static_cast<std::int32_t>(std::floor(x));
    const auto by = static_cast<std::int32_t>(std::floor(y));
    const auto bz = static_cast<std::int32_t>(std::floor(z));
    if (by < 0 || by >= 256) return false;
    const auto id = world.get_block_id(bx, by, bz);
    return id != 0U && id != 8U && id != 9U && id != 10U && id != 11U;
}

}  // namespace

std::int32_t mob_manager::spawn(mob_type type, double x, double y, double z) {
    passive_mob m;
    m.entity_id = next_id_++;
    m.type = type;
    m.x = x;
    m.y = y;
    m.z = z;
    switch (type) {
        case mob_type::chicken:      m.health = 4; break;
        case mob_type::snow_golem:   m.health = 4; break;
        case mob_type::sheep:        m.health = 8; break;
        case mob_type::silverfish:   m.health = 8; break;
        case mob_type::wolf:         m.health = 8; break;
        case mob_type::ghast:        m.health = 10; break;
        case mob_type::ocelot:       m.health = 10; break;
        case mob_type::cave_spider:  m.health = 12; break;
        case mob_type::spider:       m.health = 16; break;
        case mob_type::enderman:     m.health = 40; break;
        case mob_type::giant:        m.health = 100; break;
        case mob_type::iron_golem:   m.health = 100; break;
        case mob_type::ender_dragon: m.health = 200; break;
        default:                     m.health = is_hostile_mob(type) ? std::int16_t{20} : std::int16_t{10}; break;
    }
    m.wander_ticks_left = 20;
    mobs_.push_back(m);
    return m.entity_id;
}

void mob_manager::tick(const world_cache& world) {
    for (auto& m : mobs_) {
        if (m.hurt_ticks > 0) --m.hurt_ticks;
        if (m.attack_swing_ticks > 0) --m.attack_swing_ticks;
        if (m.wander_ticks_left <= 0) {
            m.wander_ticks_left = 40 + rng_.next_int(60);
            if (rng_.next_int(3) == 0) {
                m.vx = 0.0;
                m.vz = 0.0;
            } else {
                m.yaw_deg = rng_.next_float() * 360.0F;
                const double rad = static_cast<double>(m.yaw_deg) * (k_pi / 180.0);
                m.vx = -std::sin(rad) * k_wander_speed;
                m.vz = std::cos(rad) * k_wander_speed;
            }
        } else {
            --m.wander_ticks_left;
        }

        const double nx = m.x + m.vx;
        const double nz = m.z + m.vz;
        bool blocked = false;
        if (!is_solid_block(world, nx, m.y + 0.1, m.z)) {
            m.x = nx;
        } else {
            if (!is_solid_block(world, nx, m.y + 1.1, m.z)) {
                blocked = true;
            }
            m.vx = 0.0;
        }
        if (!is_solid_block(world, m.x, m.y + 0.1, nz)) {
            m.z = nz;
        } else {
            if (!is_solid_block(world, m.x, m.y + 1.1, nz)) {
                blocked = true;
            }
            m.vz = 0.0;
        }
        if (blocked && std::abs(m.vy) < 1e-4) {
            m.vy = 0.42;
        }

        m.vy -= k_gravity;
        const double ny = m.y + m.vy;
        if (m.vy < 0.0 && is_solid_block(world, m.x, ny, m.z)) {
            m.y = std::floor(ny) + 1.0;
            m.vy = 0.0;
        } else {
            m.y = ny;
        }
    }
}

bool mob_manager::damage(std::int32_t entity_id, std::int16_t amount) {
    if (amount <= 0) return false;
    for (auto it = mobs_.begin(); it != mobs_.end(); ++it) {
        if (it->entity_id == entity_id) {
            it->health = static_cast<std::int16_t>(it->health - amount);
            it->hurt_ticks = 10;
            // Enderman short random teleport on hit
            if (it->type == mob_type::enderman && it->health > 0) {
                it->x += static_cast<double>(rng_.next_int(7) - 3);
                it->z += static_cast<double>(rng_.next_int(7) - 3);
            }
            if (it->health <= 0) {
                mobs_.erase(it);
                return true;
            }
            return false;
        }
    }
    return false;
}

void mob_manager::sync_to_tracker(entity_tracker& tracker) const {
    for (const auto& m : mobs_) {
        tracked_entity te;
        te.entity_id = m.entity_id;
        te.kind = entity_kind::mob;
        te.mob_type = static_cast<std::int8_t>(m.type);
        te.raw_x = static_cast<std::int32_t>(std::llround(m.x * 32.0));
        te.raw_y = static_cast<std::int32_t>(std::llround(m.y * 32.0));
        te.raw_z = static_cast<std::int32_t>(std::llround(m.z * 32.0));
        tracker.upsert(te);
    }
}


std::int16_t mob_manager::tick_with_target(const world_cache& world,
                                           double tx, double ty, double tz) {
    constexpr double k_aggro_radius = 16.0;
    constexpr double k_attack_radius = 1.8;
    constexpr double k_chase_speed = 0.09;
    std::int16_t dealt_damage = 0;

    std::vector<std::size_t> exploded_indices;
    for (std::size_t i = 0; i < mobs_.size(); ++i) {
        auto& m = mobs_[i];
        if (m.attack_cooldown_ticks > 0) {
            --m.attack_cooldown_ticks;
        }
        if (is_hostile_mob(m.type)) {
            const double dx = tx - m.x;
            const double dy = ty - m.y;
            const double dz = tz - m.z;
            const double dist = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (dist <= k_aggro_radius && dist > 1e-4) {
                m.vx = (dx / dist) * k_chase_speed;
                m.vz = (dz / dist) * k_chase_speed;
                m.yaw_deg = static_cast<float>(std::atan2(-dx, dz) * (180.0 / k_pi));
                m.wander_ticks_left = 20;
                if (m.type == mob_type::skeleton && dist >= 3.5 && dist <= 14.0 && m.attack_cooldown_ticks == 0) {
                    const double spd = 1.6;
                    pending_arrows_.push_back({m.x, m.y + 1.4, m.z,
                                               (dx / dist) * spd, (dy / dist) * spd + 0.12, (dz / dist) * spd});
                    m.attack_cooldown_ticks = 40;
                    m.attack_swing_ticks = 8;
                } else if (m.type == mob_type::creeper && dist <= 3.0) {
                    ++m.fuse_ticks;
                    if (m.fuse_ticks >= 30) {
                        pending_explosions_.push_back({m.x, m.y, m.z});
                        dealt_damage = static_cast<std::int16_t>(dealt_damage + 12);
                        exploded_indices.push_back(i);
                    }
                } else if (m.type == mob_type::creeper && m.fuse_ticks > 0) {
                    --m.fuse_ticks;
                } else if (dist <= k_attack_radius && m.attack_cooldown_ticks == 0) {
                    const std::int16_t dmg = (m.type == mob_type::zombie) ? std::int16_t{3} : std::int16_t{2};
                    dealt_damage = static_cast<std::int16_t>(dealt_damage + dmg);
                    m.attack_cooldown_ticks = 20;
                    m.attack_swing_ticks = 8;
                }
            }
        }
    }
    for (auto it = exploded_indices.rbegin(); it != exploded_indices.rend(); ++it) {
        mobs_.erase(mobs_.begin() + static_cast<std::ptrdiff_t>(*it));
    }
    tick(world);
    return dealt_damage;
}


bool mob_manager::try_tame(std::int32_t entity_id, std::int16_t item_id) {
    for (auto& m : mobs_) {
        if (m.entity_id != entity_id) continue;
        if (m.type == mob_type::wolf && item_id == 352) {
            m.tamed = true;
            m.health = 20;
            return true;
        }
        if (m.type == mob_type::ocelot && item_id == 349) {
            m.tamed = true;
            return true;
        }
        return false;
    }
    return false;
}

bool mob_manager::apply_knockback(std::int32_t entity_id, double dir_x, double dir_z,
                                  double strength) {
    const double len = std::sqrt(dir_x * dir_x + dir_z * dir_z);
    if (len < 1e-6) {
        return false;
    }
    const double nx = dir_x / len;
    const double nz = dir_z / len;
    for (auto& m : mobs_) {
        if (m.entity_id != entity_id) continue;
        m.vx = m.vx * 0.5 + nx * strength;
        m.vz = m.vz * 0.5 + nz * strength;
        m.vy = std::min(m.vy * 0.5 + 0.4, 0.4);
        return true;
    }
    return false;
}

bool mob_manager::can_spawn_mob_at(const world_cache& world, mob_type type,
                                   int x, int y, int z) noexcept {
    if (y <= 0 || y >= 254) {
        return false;
    }
    const auto below = world.get_block_id(x, y - 1, z);
    const auto feet = world.get_block_id(x, y, z);
    const auto head = world.get_block_id(x, y + 1, z);
    if (feet != 0U || head != 0U) {
        return false;
    }
    const int light = static_cast<int>(std::max(world.get_block_light(x, y, z),
                                                world.get_sky_light(x, y, z)));
    if (is_hostile_mob(type)) {
        return below != 0U && below != 8U && below != 9U && light <= 7;
    }
    return below == 2U && light >= 9;
}

int mob_xp_drop(mob_type type) noexcept {
    if (type == mob_type::ender_dragon) return 20000;
    if (type == mob_type::blaze) return 10;
    if (is_hostile_mob(type)) return 5;
    if (type == mob_type::villager) return 0;
    return 2;
}

std::vector<mob_drop_item> mob_loot_drops(mob_type type) {
    switch (type) {
        case mob_type::zombie: return {{367, 1U}};                // rotten flesh
        case mob_type::skeleton: return {{352, 1U}, {262, 1U}};   // bone, arrow
        case mob_type::spider:
        case mob_type::cave_spider: return {{287, 1U}};           // string
        case mob_type::creeper: return {{289, 1U}};               // gunpowder
        case mob_type::slime: return {{341, 1U}};                 // slimeball
        case mob_type::enderman: return {{368, 1U}};              // ender pearl
        case mob_type::pig: return {{319, 1U}};                   // raw porkchop
        case mob_type::sheep: return {{35, 1U}};                  // white wool
        case mob_type::cow:
        case mob_type::mooshroom: return {{363, 1U}, {334, 1U}};  // raw beef, leather
        case mob_type::chicken: return {{365, 1U}, {288, 1U}};    // raw chicken, feather
        case mob_type::squid: return {{351, 1U}};                 // ink sac
        default: return {};
    }
}

std::size_t mob_manager::despawn_far_mobs(double px, double py, double pz, double max_dist) {
    const double max_sq = max_dist * max_dist;
    const std::size_t before = mobs_.size();
    mobs_.erase(std::remove_if(mobs_.begin(), mobs_.end(), [&](const passive_mob& m) {
        if (m.tamed) return false;
        const double dx = m.x - px;
        const double dy = m.y - py;
        const double dz = m.z - pz;
        return (dx * dx + dy * dy + dz * dz) > max_sq;
    }), mobs_.end());
    return before - mobs_.size();
}

std::size_t mob_manager::apply_sunlight_burn(const world_cache& world, std::int64_t world_time) {
    const std::int64_t mod = ((world_time % 24000LL) + 24000LL) % 24000LL;
    if (mod >= 12500LL) {
        return 0U;  // nighttime
    }
    std::size_t burned = 0U;
    for (auto it = mobs_.begin(); it != mobs_.end();) {
        if (burns_in_sunlight(it->type)) {
            const int mx = static_cast<int>(std::floor(it->x));
            const int my = static_cast<int>(std::floor(it->y + 1.5));
            const int mz = static_cast<int>(std::floor(it->z));
            if (world.get_sky_light(mx, my, mz) >= 14U) {
                ++burned;
                if (it->hurt_ticks == 0) {
                    it->health = static_cast<std::int16_t>(it->health - 1);
                    it->hurt_ticks = 20;
                }
                if (it->health <= 0) {
                    it = mobs_.erase(it);
                    continue;
                }
            }
        }
        ++it;
    }
    return burned;
}

std::size_t mob_manager::try_natural_spawn(const world_cache& world,
                                           double px, double py, double pz,
                                           std::int64_t world_time,
                                           std::size_t max_hostile,
                                           std::size_t max_passive) {
    std::size_t hostiles = 0U;
    std::size_t passives = 0U;
    for (const auto& m : mobs_) {
        if (is_hostile_mob(m.type)) ++hostiles;
        else ++passives;
    }
    const std::int64_t mod = ((world_time % 24000LL) + 24000LL) % 24000LL;
    const bool is_night = mod >= 12500LL;
    std::size_t spawned = 0U;
    for (int attempt = 0; attempt < 8; ++attempt) {
        const double ox = static_cast<double>(rng_.next_int(65) - 32);
        const double oz = static_cast<double>(rng_.next_int(65) - 32);
        if (ox * ox + oz * oz < 24.0 * 24.0) continue;
        const int sx = static_cast<int>(std::floor(px + ox));
        const int sy = static_cast<int>(std::floor(py));
        const int sz = static_cast<int>(std::floor(pz + oz));
        if (is_night && hostiles < max_hostile) {
            constexpr std::array<mob_type, 4> pool{
                mob_type::zombie, mob_type::skeleton, mob_type::spider, mob_type::creeper};
            const mob_type t = pool[static_cast<std::size_t>(rng_.next_int(static_cast<int>(pool.size())))];
            if (can_spawn_mob_at(world, t, sx, sy, sz)) {
                (void)spawn(t, static_cast<double>(sx) + 0.5, static_cast<double>(sy), static_cast<double>(sz) + 0.5);
                ++hostiles;
                ++spawned;
            }
        } else if (!is_night && passives < max_passive) {
            constexpr std::array<mob_type, 4> pool{
                mob_type::pig, mob_type::sheep, mob_type::cow, mob_type::chicken};
            const mob_type t = pool[static_cast<std::size_t>(rng_.next_int(static_cast<int>(pool.size())))];
            if (can_spawn_mob_at(world, t, sx, sy, sz)) {
                (void)spawn(t, static_cast<double>(sx) + 0.5, static_cast<double>(sy), static_cast<double>(sz) + 0.5);
                ++passives;
                ++spawned;
            }
        }
    }
    return spawned;
}

std::vector<std::array<double, 3>> mob_manager::drain_explosions() {
    std::vector<std::array<double, 3>> out;
    out.swap(pending_explosions_);
    return out;
}

std::vector<std::array<double, 6>> mob_manager::drain_arrows() {
    std::vector<std::array<double, 6>> out;
    out.swap(pending_arrows_);
    return out;
}

}  // namespace mc125::world
