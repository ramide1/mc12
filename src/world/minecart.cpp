#include "mc125/world/minecart.h"

#include <algorithm>
#include <cmath>

namespace mc125::world {

bool is_rail_block(std::uint16_t block_id) noexcept {
    return block_id == block_rail || block_id == block_powered_rail || block_id == block_detector_rail;
}

void tick_minecart(minecart_entity& cart, const world_cache& world) noexcept {
    constexpr double k_max_speed = 0.4;
    constexpr double k_gravity = 0.04;
    constexpr double k_rail_damping = 0.96;
    constexpr double k_ground_damping = 0.5;
    constexpr double k_air_damping = 0.95;

    const auto bx = static_cast<std::int32_t>(std::floor(cart.x));
    const auto by = static_cast<std::int32_t>(std::floor(cart.y));
    const auto bz = static_cast<std::int32_t>(std::floor(cart.z));

    const std::uint16_t rail_id = world.get_block_id(bx, by, bz);
    if (is_rail_block(rail_id)) {
        cart.on_rail = true;
        cart.y = static_cast<double>(by) + 0.0625;
        cart.vy = 0.0;

        const std::uint8_t meta = world.get_metadata(bx, by, bz);
        if (rail_id == block_powered_rail) {
            const bool powered = (meta & 0x08U) != 0U;
            const std::uint8_t orient = static_cast<std::uint8_t>(meta & 0x07U);
            if (powered) {
                const double speed = std::hypot(cart.vx, cart.vz);
                if (speed > 0.01) {
                    const double boost = 0.06;
                    cart.vx += (cart.vx / speed) * boost;
                    cart.vz += (cart.vz / speed) * boost;
                } else if (orient == 0U) {
                    cart.vz += 0.06;
                } else if (orient == 1U) {
                    cart.vx += 0.06;
                }
            } else {
                cart.vx *= 0.5;
                cart.vz *= 0.5;
                if (std::hypot(cart.vx, cart.vz) < 0.03) {
                    cart.vx = 0.0;
                    cart.vz = 0.0;
                }
            }
        }

        cart.vx = std::clamp(cart.vx, -k_max_speed, k_max_speed);
        cart.vz = std::clamp(cart.vz, -k_max_speed, k_max_speed);
        cart.x += cart.vx;
        cart.z += cart.vz;
        cart.vx *= k_rail_damping;
        cart.vz *= k_rail_damping;
        return;
    }

    cart.on_rail = false;
    cart.vy -= k_gravity;
    cart.x += cart.vx;
    cart.y += cart.vy;
    cart.z += cart.vz;

    const auto below_y = static_cast<std::int32_t>(std::floor(cart.y - 0.01));
    if (below_y >= 0 && world.get_block_id(bx, below_y, bz) != 0U) {
        cart.y = static_cast<double>(below_y + 1);
        cart.vy = 0.0;
        cart.vx *= k_ground_damping;
        cart.vz *= k_ground_damping;
    } else {
        cart.vx *= k_air_damping;
        cart.vz *= k_air_damping;
    }
}

void tick_boat(boat_entity& boat, const world_cache& world,
               double thrust_x, double thrust_z) noexcept {
    const auto bx = static_cast<std::int32_t>(std::floor(boat.x));
    const auto by = static_cast<std::int32_t>(std::floor(boat.y));
    const auto bz = static_cast<std::int32_t>(std::floor(boat.z));
    const std::uint16_t bid = (by >= 0 && by < 256) ? world.get_block_id(bx, by, bz) : 0U;
    boat.in_water = (bid == 8U || bid == 9U);

    if (boat.in_water) {
        boat.vy = std::min(0.12, boat.vy + 0.04);
        boat.vx += thrust_x * 0.04;
        boat.vz += thrust_z * 0.04;
        const double speed = std::hypot(boat.vx, boat.vz);
        constexpr double k_max_boat_speed = 0.35;
        if (speed > k_max_boat_speed) {
            const double scale = k_max_boat_speed / speed;
            boat.vx *= scale;
            boat.vz *= scale;
        }
        boat.vx *= 0.90;
        boat.vz *= 0.90;
    } else {
        boat.vy = std::max(-0.8, boat.vy - 0.04);
        boat.vx *= 0.50;
        boat.vz *= 0.50;
    }

    boat.x += boat.vx;
    boat.y += boat.vy;
    boat.z += boat.vz;
}

}  // namespace mc125::world
