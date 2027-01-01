#include "mc125/world/block_ticks.h"

#include <algorithm>
#include <cmath>
#include <array>
#include <deque>
#include <utility>

namespace mc125::world {

namespace {

struct offset3 {
    std::int32_t dx;
    std::int32_t dy;
    std::int32_t dz;
};

constexpr std::array<offset3, 4> k_horizontal_offsets{{
    {1, 0, 0},
    {-1, 0, 0},
    {0, 0, 1},
    {0, 0, -1},
}};

constexpr std::array<offset3, 6> k_all_offsets{{
    {1, 0, 0},
    {-1, 0, 0},
    {0, 1, 0},
    {0, -1, 0},
    {0, 0, 1},
    {0, 0, -1},
}};

bool is_powered_lever(std::uint16_t block_id, std::uint8_t meta) noexcept {
    return block_id == block_lever && (meta & 0x08U) != 0U;
}

bool is_block_receiving_power(const world_cache& world,
                              std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
    for (const auto& off : k_all_offsets) {
        const auto nx = x + off.dx;
        const auto ny = y + off.dy;
        const auto nz = z + off.dz;
        if (ny < 0 || ny >= 256) continue;
        const auto nid = world.get_block_id(nx, ny, nz);
        const auto nmeta = world.get_metadata(nx, ny, nz);
        if (is_powered_lever(nid, nmeta)) return true;
        if (nid == block_stone_button && (nmeta & 0x08U) != 0U) return true;
        if ((nid == block_stone_pressure_plate || nid == block_wood_pressure_plate) && (nmeta & 0x01U) != 0U) return true;
        if (nid == block_redstone_wire && nmeta > 0U) return true;
    }
    return false;
}

void schedule_if_present(block_tick_scheduler* scheduler,
                         std::int32_t x, std::int32_t y, std::int32_t z,
                         std::uint16_t block_id, std::int64_t delay_ticks) {
    if (scheduler != nullptr) {
        scheduler->schedule(x, y, z, block_id, delay_ticks);
    }
}

void handle_fluid_contact(world_cache& world,
                          std::int32_t x, std::int32_t y, std::int32_t z,
                          bool source_is_water,
                          std::uint16_t target_id, std::uint8_t target_meta) {
    if (source_is_water && is_lava_block(target_id)) {
        const std::uint16_t result = (target_id == block_lava_still && target_meta == 0U)
                                         ? block_obsidian
                                         : block_cobblestone;
        world.set_block(x, y, z, result, 0);
    } else if (!source_is_water && is_water_block(target_id)) {
        world.set_block(x, y, z, block_cobblestone, 0);
    }
}

}  // namespace

bool is_water_block(std::uint16_t block_id) noexcept {
    return block_id == block_water_flowing || block_id == block_water_still;
}

bool is_lava_block(std::uint16_t block_id) noexcept {
    return block_id == block_lava_flowing || block_id == block_lava_still;
}

bool is_fluid_block(std::uint16_t block_id) noexcept {
    return is_water_block(block_id) || is_lava_block(block_id);
}

void block_tick_scheduler::schedule(std::int32_t x, std::int32_t y, std::int32_t z,
                                    std::uint16_t block_id, std::int64_t delay_ticks) {
    if (delay_ticks < 0) delay_ticks = 0;
    const scheduled_tick_key key{x, y, z, block_id};
    if (!pending_.insert(key).second) {
        return;
    }
    queue_.push(scheduled_tick{x, y, z, block_id, current_tick_ + delay_ticks, next_seq_++});
}

std::size_t block_tick_scheduler::tick(world_cache& world) {
    ++current_tick_;
    if (queue_.empty() || queue_.top().scheduled_time > current_tick_) {
        return 0;
    }
    std::vector<scheduled_tick> due;
    while (!queue_.empty() && queue_.top().scheduled_time <= current_tick_) {
        const scheduled_tick entry = queue_.top();
        queue_.pop();
        pending_.erase(scheduled_tick_key{entry.x, entry.y, entry.z, entry.block_id});
        due.push_back(entry);
    }

    std::size_t executed = 0;
    for (const auto& entry : due) {
        if (is_fluid_block(entry.block_id)) {
            (void)step_fluid_tick(world, entry.x, entry.y, entry.z, this);
            ++executed;
        } else if (entry.block_id == 12U || entry.block_id == 13U || entry.block_id == 122U) {
            if (step_falling_block(world, entry.x, entry.y, entry.z)) {
                ++executed;
            }
        } else if (entry.block_id == block_redstone_torch_off ||
                   entry.block_id == block_redstone_torch_on) {
            if (step_redstone_torch(world, entry.x, entry.y, entry.z)) {
                for (const auto& off : k_all_offsets) {
                    const auto nx = entry.x + off.dx;
                    const auto ny = entry.y + off.dy;
                    const auto nz = entry.z + off.dz;
                    if (world.get_block_id(nx, ny, nz) == block_redstone_wire) {
                        (void)propagate_redstone_network(world, nx, ny, nz);
                    }
                }
            }
            ++executed;
        } else if (entry.block_id == block_redstone_wire) {
            (void)propagate_redstone_network(world, entry.x, entry.y, entry.z);
            ++executed;
        } else if (entry.block_id == block_piston || entry.block_id == block_sticky_piston) {
            (void)step_piston(world, entry.x, entry.y, entry.z);
            ++executed;
        } else if (entry.block_id == block_stone_button) {
            if (step_button_tick(world, entry.x, entry.y, entry.z)) {
                for (const auto& off : k_all_offsets) {
                    const auto nx = entry.x + off.dx;
                    const auto ny = entry.y + off.dy;
                    const auto nz = entry.z + off.dz;
                    if (world.get_block_id(nx, ny, nz) == block_redstone_wire) {
                        (void)propagate_redstone_network(world, nx, ny, nz);
                    }
                }
            }
            ++executed;
        } else if (entry.block_id == block_redstone_repeater_off ||
                   entry.block_id == block_redstone_repeater_on) {
            if (step_redstone_repeater(world, entry.x, entry.y, entry.z)) {
                for (const auto& off : k_horizontal_offsets) {
                    const auto nx = entry.x + off.dx;
                    const auto nz = entry.z + off.dz;
                    if (world.get_block_id(nx, entry.y, nz) == block_redstone_wire) {
                        (void)propagate_redstone_network(world, nx, entry.y, nz);
                    }
                }
            }
            ++executed;
        } else if (entry.block_id == block_redstone_lamp_off ||
                   entry.block_id == block_redstone_lamp_on) {
            (void)step_redstone_lamp(world, entry.x, entry.y, entry.z);
            ++executed;
        }
    }
    return executed;
}

bool step_fluid_tick(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z,
                     block_tick_scheduler* scheduler) {
    if (y < 0 || y >= 256) return false;
    const auto id = world.get_block_id(x, y, z);
    if (!is_fluid_block(id)) return false;

    const bool is_water = is_water_block(id);
    const std::uint16_t flowing_id = is_water ? block_water_flowing : block_lava_flowing;
    const std::uint8_t step = is_water ? 1U : 2U;
    const std::uint8_t max_level = is_water ? 7U : 6U;
    const std::int64_t delay = is_water ? water_tick_delay : lava_tick_delay;
    const std::uint8_t meta = world.get_metadata(x, y, z);
    const bool is_source = (meta == 0U);
    const bool is_falling = (meta & 0x08U) != 0U;

    bool changed = false;

    // 1. Decay non-source flowing blocks if they lost supporting fluid.
    if (!is_source) {
        bool supported = false;
        if (y + 1 < 256) {
            const auto above_id = world.get_block_id(x, y + 1, z);
            if ((is_water && is_water_block(above_id)) || (!is_water && is_lava_block(above_id))) {
                supported = true;
            }
        }
        if (!supported && !is_falling) {
            std::uint8_t best_neighbor = 16U;
            for (const auto& off : k_horizontal_offsets) {
                const auto nx = x + off.dx;
                const auto nz = z + off.dz;
                const auto nid = world.get_block_id(nx, y, nz);
                if ((is_water && is_water_block(nid)) || (!is_water && is_lava_block(nid))) {
                    const auto nmeta = world.get_metadata(nx, y, nz);
                    const std::uint8_t eff = (nmeta & 0x08U) != 0U ? 0U : nmeta;
                    best_neighbor = std::min(best_neighbor, eff);
                }
            }
            if (best_neighbor >= meta) {
                world.set_block(x, y, z, block_air, 0);
                for (const auto& off : k_horizontal_offsets) {
                    const auto nx = x + off.dx;
                    const auto nz = z + off.dz;
                    const auto nid = world.get_block_id(nx, y, nz);
                    if ((is_water && is_water_block(nid)) || (!is_water && is_lava_block(nid))) {
                        schedule_if_present(scheduler, nx, y, nz, nid, delay);
                    }
                }
                if (y > 0) {
                    const auto below_id = world.get_block_id(x, y - 1, z);
                    if ((is_water && is_water_block(below_id)) ||
                        (!is_water && is_lava_block(below_id))) {
                        schedule_if_present(scheduler, x, y - 1, z, below_id, delay);
                    }
                }
                return true;
            }
        } else if (!supported && is_falling) {
            world.set_block(x, y, z, block_air, 0);
            if (y > 0) {
                const auto below_id = world.get_block_id(x, y - 1, z);
                if ((is_water && is_water_block(below_id)) ||
                    (!is_water && is_lava_block(below_id))) {
                    schedule_if_present(scheduler, x, y - 1, z, below_id, delay);
                }
            }
            return true;
        }
    }

    // 2. Flow straight down if space below is air or opposite fluid.
    if (y > 0) {
        const auto below_id = world.get_block_id(x, y - 1, z);
        const auto below_meta = world.get_metadata(x, y - 1, z);
        if (below_id == block_air) {
            world.set_block(x, y - 1, z, flowing_id, 8U);
            schedule_if_present(scheduler, x, y - 1, z, flowing_id, delay);
            return true;
        }
        if ((is_water && is_lava_block(below_id)) || (!is_water && is_water_block(below_id))) {
            handle_fluid_contact(world, x, y - 1, z, is_water, below_id, below_meta);
            return true;
        }
        if ((is_water && is_water_block(below_id)) || (!is_water && is_lava_block(below_id))) {
            // If liquid is directly resting on same fluid, continue to horizontal spread only
            // when source or falling isn't solely draining downward.
            if (is_falling) {
                return false;
            }
        }
    }

    // 3. Horizontal spread to N/S/E/W neighbors.
    const std::uint8_t next_meta = is_falling ? step : static_cast<std::uint8_t>(meta + step);
    if (next_meta <= max_level) {
        for (const auto& off : k_horizontal_offsets) {
            const auto nx = x + off.dx;
            const auto nz = z + off.dz;
            const auto nid = world.get_block_id(nx, y, nz);
            const auto nmeta = world.get_metadata(nx, y, nz);
            if (nid == block_air) {
                world.set_block(nx, y, nz, flowing_id, next_meta);
                schedule_if_present(scheduler, nx, y, nz, flowing_id, delay);
                changed = true;
            } else if ((is_water && is_lava_block(nid)) || (!is_water && is_water_block(nid))) {
                handle_fluid_contact(world, nx, y, nz, is_water, nid, nmeta);
                changed = true;
            }
        }
    }

    return changed;
}

std::uint8_t compute_wire_power(const world_cache& world,
                                std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
    std::uint8_t max_power = 0U;
    for (const auto& off : k_all_offsets) {
        const auto nx = x + off.dx;
        const auto ny = y + off.dy;
        const auto nz = z + off.dz;
        if (ny < 0 || ny >= 256) continue;
        const auto nid = world.get_block_id(nx, ny, nz);
        const auto nmeta = world.get_metadata(nx, ny, nz);
        if (nid == block_redstone_torch_on || nid == block_redstone_repeater_on || is_powered_lever(nid, nmeta) ||
            (nid == block_stone_button && (nmeta & 0x08U) != 0U) ||
            ((nid == block_stone_pressure_plate || nid == block_wood_pressure_plate) && (nmeta & 0x01U) != 0U)) {
            return 15U;
        }
        if (nid == block_redstone_wire && nmeta > 1U) {
            const auto decayed = static_cast<std::uint8_t>(nmeta - 1U);
            max_power = std::max(max_power, decayed);
        }
    }
    return max_power;
}

std::size_t propagate_redstone_network(world_cache& world,
                                       std::int32_t start_x, std::int32_t start_y, std::int32_t start_z) {
    struct pos3 {
        std::int32_t x;
        std::int32_t y;
        std::int32_t z;
    };

    std::deque<pos3> pending;
    pending.push_back(pos3{start_x, start_y, start_z});
    std::size_t changed_count = 0U;
    std::size_t safety_limit = 4096U;

    while (!pending.empty() && safety_limit > 0U) {
        --safety_limit;
        const auto p = pending.front();
        pending.pop_front();
        if (p.y < 0 || p.y >= 256) continue;
        if (world.get_block_id(p.x, p.y, p.z) != block_redstone_wire) continue;

        const auto old_power = world.get_metadata(p.x, p.y, p.z);
        const auto new_power = compute_wire_power(world, p.x, p.y, p.z);
        if (new_power != old_power) {
            world.set_block(p.x, p.y, p.z, block_redstone_wire, new_power);
            ++changed_count;
            for (const auto& off : k_horizontal_offsets) {
                const auto nx = p.x + off.dx;
                const auto nz = p.z + off.dz;
                if (world.get_block_id(nx, p.y, nz) == block_redstone_wire) {
                    pending.push_back(pos3{nx, p.y, nz});
                }
            }
        }
    }
    return changed_count;
}

bool step_redstone_torch(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z) {
    if (y < 0 || y >= 256) return false;
    const auto id = world.get_block_id(x, y, z);
    if (id != block_redstone_torch_off && id != block_redstone_torch_on) return false;

    const auto meta = world.get_metadata(x, y, z);
    std::int32_t sx = x;
    std::int32_t sy = y;
    std::int32_t sz = z;
    switch (meta) {
        case 1:
            sx = x - 1;
            break;
        case 2:
            sx = x + 1;
            break;
        case 3:
            sz = z - 1;
            break;
        case 4:
            sz = z + 1;
            break;
        default:
            sy = y - 1;
            break;
    }

    const bool powered = (sy >= 0 && sy < 256) && is_block_receiving_power(world, sx, sy, sz);
    const std::uint16_t desired_id = powered ? block_redstone_torch_off : block_redstone_torch_on;
    if (desired_id != id) {
        world.set_block(x, y, z, desired_id, meta);
        return true;
    }
    return false;
}


bool step_redstone_repeater(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z) {
    if (y < 0 || y >= 256) return false;
    const auto id = world.get_block_id(x, y, z);
    if (id != block_redstone_repeater_off && id != block_redstone_repeater_on) return false;

    const auto meta = world.get_metadata(x, y, z);
    const std::uint8_t facing = meta & 0x03U;  // 0=N(-Z), 1=E(+X), 2=S(+Z), 3=W(-X)
    std::int32_t ix = x;
    std::int32_t iz = z;
    switch (facing) {
        case 0: iz = z + 1; break;  // input from south
        case 1: ix = x - 1; break;  // input from west
        case 2: iz = z - 1; break;  // input from north
        default: ix = x + 1; break; // input from east
    }
    const auto in_id = world.get_block_id(ix, y, iz);
    const auto in_meta = world.get_metadata(ix, y, iz);
    const bool powered = (in_id == block_redstone_torch_on) ||
                         (in_id == block_redstone_repeater_on) ||
                         is_powered_lever(in_id, in_meta) ||
                         (in_id == block_redstone_wire && in_meta > 0U);
    const std::uint16_t desired = powered ? block_redstone_repeater_on : block_redstone_repeater_off;
    if (desired != id) {
        world.set_block(x, y, z, desired, meta);
        return true;
    }
    return false;
}


bool activate_button(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z,
                     block_tick_scheduler* scheduler) {
    if (world.get_block_id(x, y, z) != block_stone_button) {
        return false;
    }
    const std::uint8_t meta = world.get_metadata(x, y, z);
    if ((meta & 0x08U) != 0U) {
        return false;
    }
    world.set_block(x, y, z, block_stone_button, static_cast<std::uint8_t>(meta | 0x08U));
    schedule_if_present(scheduler, x, y, z, block_stone_button, button_tick_delay);
    for (const auto& off : k_all_offsets) {
        const auto nx = x + off.dx;
        const auto ny = y + off.dy;
        const auto nz = z + off.dz;
        if (world.get_block_id(nx, ny, nz) == block_redstone_wire) {
            (void)propagate_redstone_network(world, nx, ny, nz);
        }
    }
    return true;
}

bool step_button_tick(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z) {
    if (world.get_block_id(x, y, z) != block_stone_button) {
        return false;
    }
    const std::uint8_t meta = world.get_metadata(x, y, z);
    if ((meta & 0x08U) == 0U) {
        return false;
    }
    world.set_block(x, y, z, block_stone_button, static_cast<std::uint8_t>(meta & ~0x08U));
    return true;
}

bool step_pressure_plate_tick(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z,
                              bool entity_on_plate, block_tick_scheduler* scheduler) {
    const std::uint16_t id = world.get_block_id(x, y, z);
    if (id != block_stone_pressure_plate && id != block_wood_pressure_plate) {
        return false;
    }
    const std::uint8_t meta = world.get_metadata(x, y, z);
    const bool currently_on = (meta & 0x01U) != 0U;
    if (entity_on_plate == currently_on) {
        if (entity_on_plate) {
            schedule_if_present(scheduler, x, y, z, id, pressure_plate_tick_delay);
        }
        return false;
    }
    const std::uint8_t new_meta = entity_on_plate ? static_cast<std::uint8_t>(meta | 0x01U)
                                                  : static_cast<std::uint8_t>(meta & ~0x01U);
    world.set_block(x, y, z, id, new_meta);
    if (entity_on_plate) {
        schedule_if_present(scheduler, x, y, z, id, pressure_plate_tick_delay);
    }
    for (const auto& off : k_all_offsets) {
        const auto nx = x + off.dx;
        const auto ny = y + off.dy;
        const auto nz = z + off.dz;
        if (world.get_block_id(nx, ny, nz) == block_redstone_wire) {
            (void)propagate_redstone_network(world, nx, ny, nz);
        }
    }
    return true;
}

bool try_sleep_in_bed(std::int64_t& world_time, bool hostile_nearby) noexcept {
    if (hostile_nearby) {
        return false;
    }
    const std::int64_t day_time = ((world_time % 24000) + 24000) % 24000;
    if (day_time < 12541 || day_time > 23458) {
        return false;
    }
    world_time += (24000 - day_time);
    return true;
}


bool step_piston(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z) {
    const std::uint16_t id = world.get_block_id(x, y, z);
    if (id != block_piston && id != block_sticky_piston) {
        return false;
    }
    const bool sticky = (id == block_sticky_piston);
    const std::uint8_t meta = world.get_metadata(x, y, z);
    const bool extended = (meta & 0x08U) != 0U;
    const std::uint8_t facing = static_cast<std::uint8_t>(meta & 0x07U);

    // MC 1.2.5 piston facing: 0=-Y, 1=+Y, 2=-Z, 3=+Z, 4=-X, 5=+X
    std::int32_t dx = 0, dy = 0, dz = 0;
    switch (facing) {
        case 0U: dy = -1; break;
        case 1U: dy = 1; break;
        case 2U: dz = -1; break;
        case 3U: dz = 1; break;
        case 4U: dx = -1; break;
        case 5U: dx = 1; break;
        default: return false;
    }

    const bool powered = is_block_receiving_power(world, x, y, z);
    if (powered && !extended) {
        constexpr int k_max_push = 12;
        int count = 0;
        while (count < k_max_push) {
            const std::int32_t cx = x + dx * (count + 1);
            const std::int32_t cy = y + dy * (count + 1);
            const std::int32_t cz = z + dz * (count + 1);
            if (cy < 0 || cy >= 256) return false;
            const std::uint16_t bid = world.get_block_id(cx, cy, cz);
            if (bid == block_air) break;
            if (bid == 7U || bid == block_obsidian || bid == block_piston_head) return false;
            ++count;
        }
        // Check space after the push chain.
        const std::int32_t end_x = x + dx * (count + 1);
        const std::int32_t end_y = y + dy * (count + 1);
        const std::int32_t end_z = z + dz * (count + 1);
        if (end_y < 0 || end_y >= 256 || world.get_block_id(end_x, end_y, end_z) != block_air) {
            return false;
        }
        for (int i = count; i >= 1; --i) {
            const std::int32_t sx = x + dx * i;
            const std::int32_t sy = y + dy * i;
            const std::int32_t sz = z + dz * i;
            world.set_block(sx + dx, sy + dy, sz + dz, world.get_block_id(sx, sy, sz), world.get_metadata(sx, sy, sz));
        }
        const std::uint8_t head_meta = static_cast<std::uint8_t>(facing | (sticky ? 0x08U : 0x00U));
        world.set_block(x + dx, y + dy, z + dz, block_piston_head, head_meta);
        world.set_block(x, y, z, id, static_cast<std::uint8_t>(facing | 0x08U));
        return true;
    }

    if (!powered && extended) {
        const std::int32_t hx = x + dx;
        const std::int32_t hy = y + dy;
        const std::int32_t hz = z + dz;
        world.set_block(hx, hy, hz, block_air, 0);
        if (sticky) {
            const std::int32_t px = x + dx * 2;
            const std::int32_t py = y + dy * 2;
            const std::int32_t pz = z + dz * 2;
            if (py >= 0 && py < 256) {
                const std::uint16_t pid = world.get_block_id(px, py, pz);
                if (pid != block_air && pid != 7U && pid != block_obsidian) {
                    world.set_block(hx, hy, hz, pid, world.get_metadata(px, py, pz));
                    world.set_block(px, py, pz, block_air, 0);
                }
            }
        }
        world.set_block(x, y, z, id, facing);
        return true;
    }
    return false;
}

std::size_t detonate_tnt(world_cache& world, std::int32_t cx, std::int32_t cy, std::int32_t cz,
                         int radius) {
    if (radius <= 0) {
        return 0U;
    }
    const int r2 = radius * radius;
    std::size_t cleared = 0U;
    for (int dx = -radius; dx <= radius; ++dx) {
        for (int dy = -radius; dy <= radius; ++dy) {
            for (int dz = -radius; dz <= radius; ++dz) {
                if (dx * dx + dy * dy + dz * dz > r2) {
                    continue;
                }
                const std::int32_t bx = cx + dx;
                const std::int32_t by = cy + dy;
                const std::int32_t bz = cz + dz;
                if (by < 0 || by >= 256) {
                    continue;
                }
                const std::uint16_t bid = world.get_block_id(bx, by, bz);
                if (bid == block_air || bid == 7U || bid == block_obsidian) {
                    continue;
                }
                world.set_block(bx, by, bz, block_air, 0U);
                ++cleared;
            }
        }
    }
    return cleared;
}

std::uint8_t cycle_note_block(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z) {
    if (world.get_block_id(x, y, z) != block_note_block) {
        return 0U;
    }
    const std::uint8_t cur = world.get_metadata(x, y, z);
    const std::uint8_t next = static_cast<std::uint8_t>((cur + 1U) % 25U);
    world.set_block(x, y, z, block_note_block, next);
    return next;
}

float note_block_pitch_hz(std::uint8_t note_index) noexcept {
    const int clamped = static_cast<int>(note_index % 25U);
    return 185.0F * std::pow(2.0F, static_cast<float>(clamped) / 12.0F);
}

bool trigger_dispenser(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z,
                       std::uint8_t facing, std::int16_t ammo_item_id,
                       projectile_manager* projectiles) {
    if (world.get_block_id(x, y, z) != block_dispenser) {
        return false;
    }
    double dx = 0.0, dz = 0.0;
    switch (facing) {
        case 2U: dz = -1.0; break;
        case 3U: dz = 1.0; break;
        case 4U: dx = -1.0; break;
        case 5U: dx = 1.0; break;
        default: return false;
    }
    if (ammo_item_id == 262 && projectiles != nullptr) {
        projectiles->spawn_arrow(static_cast<double>(x) + 0.5 + dx * 0.7,
                                 static_cast<double>(y) + 0.5,
                                 static_cast<double>(z) + 0.5 + dz * 0.7,
                                 dx * 1.1, 0.1, dz * 1.1, 6);
        return true;
    }
    return false;
}


bool is_block_quasi_powered(const world_cache& world,
                            std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
    if (compute_wire_power(world, x, y, z) > 0U) {
        return true;
    }
    if (y + 1 < 256 && compute_wire_power(world, x, y + 1, z) > 0U) {
        return true;
    }
    return false;
}

bool step_random_block_tick(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z,
                            rng::java_random& rng) {
    const std::uint16_t id = world.get_block_id(x, y, z);
    const std::uint8_t meta = world.get_metadata(x, y, z);
    if (id == 59U) {  // wheat
        if (meta < 7U && rng.next_int(3) == 0) {
            world.set_block(x, y, z, 59U, static_cast<std::uint8_t>(meta + 1U));
            return true;
        }
        return false;
    }
    if (id == 83U) {  // sugarcane
        if (y + 1 < 256 && world.get_block_id(x, y + 1, z) == 0U) {
            int height = 1;
            while (y - height >= 0 && world.get_block_id(x, y - height, z) == 83U && height < 3) {
                ++height;
            }
            if (height < 3) {
                world.set_block(x, y + 1, z, 83U, 0U);
                return true;
            }
        }
        return false;
    }
    if (id == 39U || id == 40U) {  // brown/red mushroom spread
        const std::int32_t tx = x + rng.next_int(3) - 1;
        const std::int32_t tz = z + rng.next_int(3) - 1;
        if (world.get_block_id(tx, y, tz) == 0U && y > 0 && world.get_block_id(tx, y - 1, tz) != 0U) {
            world.set_block(tx, y, tz, id, 0U);
            return true;
        }
        return false;
    }
    if (id == 6U) {  // sapling -> oak trunk + leaves
        if (y + 5 < 256 && world.get_block_id(x, y + 1, z) == 0U) {
            const std::uint8_t tree_meta = static_cast<std::uint8_t>(meta & 0x03U);
            for (int dy = 0; dy < 4; ++dy) {
                world.set_block(x, y + dy, z, 17U, tree_meta);
            }
            for (int dx = -1; dx <= 1; ++dx) {
                for (int dz = -1; dz <= 1; ++dz) {
                    world.set_block(x + dx, y + 4, z + dz, 18U, tree_meta);
                }
            }
            return true;
        }
        return false;
    }
    if (id == 2U) {  // grass spread to nearby dirt (3)
        const std::int32_t tx = x + rng.next_int(3) - 1;
        const std::int32_t ty = y + rng.next_int(3) - 1;
        const std::int32_t tz = z + rng.next_int(3) - 1;
        if (world.get_block_id(tx, ty, tz) == 3U && ty + 1 < 256 &&
            world.get_block_id(tx, ty + 1, tz) == 0U) {
            world.set_block(tx, ty, tz, 2U, 0U);
            return true;
        }
        return false;
    }
    return false;
}

bool step_redstone_lamp(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z) {
    const std::uint16_t id = world.get_block_id(x, y, z);
    if (id != block_redstone_lamp_off && id != block_redstone_lamp_on) {
        return false;
    }
    bool powered = is_block_receiving_power(world, x, y, z);
    if (!powered) {
        for (const auto& off : k_all_offsets) {
            const auto nid = world.get_block_id(x + off.dx, y + off.dy, z + off.dz);
            if (nid == block_redstone_torch_on || nid == block_redstone_repeater_on) {
                powered = true;
                break;
            }
        }
    }
    const std::uint16_t desired = powered ? block_redstone_lamp_on : block_redstone_lamp_off;
    if (id == desired) {
        return false;
    }
    world.set_block(x, y, z, desired, 0U);
    return true;
}

bool try_activate_end_portal(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z) {
    if (world.get_block_id(x, y, z) != 120U) {
        return false;
    }
    const std::uint8_t meta = world.get_metadata(x, y, z);
    if ((meta & 0x04U) == 0U) {
        world.set_block(x, y, z, 120U, static_cast<std::uint8_t>(meta | 0x04U));
    }
    // Search candidate 3x3 portal centers near this frame block.
    for (int ox = -2; ox <= 2; ++ox) {
        for (int oz = -2; oz <= 2; ++oz) {
            const std::int32_t cx = x + ox;
            const std::int32_t cz = z + oz;
            bool complete = true;
            for (int i = -1; i <= 1 && complete; ++i) {
                const std::int32_t coords[4][2] = {
                    {cx + i, cz - 2}, {cx + i, cz + 2}, {cx - 2, cz + i}, {cx + 2, cz + i}
                };
                for (const auto& pt : coords) {
                    if (world.get_block_id(pt[0], y, pt[1]) != 120U ||
                        (world.get_metadata(pt[0], y, pt[1]) & 0x04U) == 0U) {
                        complete = false;
                        break;
                    }
                }
            }
            if (complete) {
                for (int px = -1; px <= 1; ++px) {
                    for (int pz = -1; pz <= 1; ++pz) {
                        world.set_block(cx + px, y, cz + pz, 119U, 0U);
                    }
                }
                return true;
            }
        }
    }
    return false;
}

float charge_bow_velocity(int draw_ticks) noexcept {
    if (draw_ticks <= 0) return 0.0F;
    float f = static_cast<float>(draw_ticks) / 20.0F;
    f = (f * f + f * 2.0F) / 3.0F;
    if (f > 1.0F) f = 1.0F;
    return f * 3.0F;
}

int charge_bow_damage(int draw_ticks) noexcept {
    if (draw_ticks <= 0) return 0;
    const float ratio = (draw_ticks >= 20) ? 1.0F : (static_cast<float>(draw_ticks) / 20.0F);
    return 1 + static_cast<int>(ratio * 8.0F);
}

std::int16_t try_use_bucket(world_cache& world,
                            std::int32_t x, std::int32_t y, std::int32_t z,
                            std::int16_t bucket_item_id) {
    const std::uint16_t id = world.get_block_id(x, y, z);
    const std::uint8_t meta = world.get_metadata(x, y, z);
    if (bucket_item_id == 325) {  // empty bucket
        if ((id == 8U || id == 9U) && meta == 0U) {
            world.set_block(x, y, z, 0U, 0U);
            return 326;  // water bucket
        }
        if ((id == 10U || id == 11U) && meta == 0U) {
            world.set_block(x, y, z, 0U, 0U);
            return 327;  // lava bucket
        }
        return -1;
    }
    if (bucket_item_id == 326 && id == 0U) {
        world.set_block(x, y, z, 9U, 0U);
        return 325;
    }
    if (bucket_item_id == 327 && id == 0U) {
        world.set_block(x, y, z, 11U, 0U);
        return 325;
    }
    return -1;
}

bool try_use_flint_and_steel(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z) {
    const std::uint16_t id = world.get_block_id(x, y, z);
    if (id == block_tnt) {
        (void)detonate_tnt(world, x, y, z, 3);
        return true;
    }
    if (id == block_air && y >= 0 && y < 256) {
        world.set_block(x, y, z, 51U, 0U);  // fire
        return true;
    }
    return false;
}

void fishing_bobber::tick(const world_cache& world, rng::java_random& rng) noexcept {
    const auto bx = static_cast<std::int32_t>(std::floor(x));
    const auto by = static_cast<std::int32_t>(std::floor(y));
    const auto bz = static_cast<std::int32_t>(std::floor(z));
    const std::uint16_t bid = world.get_block_id(bx, by, bz);
    in_water = (bid == block_water_flowing || bid == block_water_still);
    if (in_water) {
        vy = 0.0;
        if (ticks_until_bite > 0) {
            --ticks_until_bite;
            if (ticks_until_bite == 0) {
                bite_ready = true;
            }
        } else if (rng.next_int(100) == 0) {
            bite_ready = true;
        }
    } else {
        vy = (vy - 0.04) * 0.92;
        y += vy;
    }
}


bool step_falling_block(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z) {
    const std::uint16_t id = world.get_block_id(x, y, z);
    if (id != 12U && id != 13U && id != 122U) {
        return false;
    }
    const auto can_fall_into = [](std::uint16_t below) noexcept -> bool {
        return below == block_air || below == 51U ||
               below == block_water_flowing || below == block_water_still ||
               below == block_lava_flowing || below == block_lava_still;
    };
    std::int32_t dest_y = y;
    while (dest_y > 0 && can_fall_into(world.get_block_id(x, dest_y - 1, z))) {
        --dest_y;
    }
    if (dest_y == y) {
        return false;
    }
    const std::uint8_t meta = world.get_metadata(x, y, z);
    world.set_block(x, y, z, block_air, 0U);
    world.set_block(x, dest_y, z, id, meta);
    return true;
}

}  // namespace mc125::world
