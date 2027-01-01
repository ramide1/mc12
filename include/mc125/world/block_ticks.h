#pragma once

#include "mc125/world/chunk.h"
#include "mc125/rng/java_random.h"
#include "mc125/world/projectiles.h"

#include <cstddef>
#include <cstdint>
#include <queue>
#include <unordered_set>
#include <vector>

namespace mc125::world {

// Vanilla MC 1.2.5 block IDs used by fluid & redstone simulation ticks.
constexpr std::uint16_t block_air = 0;
constexpr std::uint16_t block_cobblestone = 4;
constexpr std::uint16_t block_water_flowing = 8;
constexpr std::uint16_t block_water_still = 9;
constexpr std::uint16_t block_lava_flowing = 10;
constexpr std::uint16_t block_lava_still = 11;
constexpr std::uint16_t block_obsidian = 49;
constexpr std::uint16_t block_redstone_wire = 55;
constexpr std::uint16_t block_lever = 69;
constexpr std::uint16_t block_redstone_torch_off = 75;
constexpr std::uint16_t block_redstone_torch_on = 76;
constexpr std::uint16_t block_redstone_repeater_off = 93;
constexpr std::uint16_t block_dispenser = 23;
constexpr std::uint16_t block_note_block = 25;
constexpr std::uint16_t block_bed = 26;
constexpr std::uint16_t block_tnt = 46;
constexpr std::uint16_t block_sticky_piston = 29;
constexpr std::uint16_t block_piston = 33;
constexpr std::uint16_t block_piston_head = 34;
constexpr std::uint16_t block_stone_pressure_plate = 70;
constexpr std::uint16_t block_wood_pressure_plate = 72;
constexpr std::uint16_t block_stone_button = 77;
constexpr std::uint16_t block_redstone_repeater_on = 94;
constexpr std::uint16_t block_redstone_lamp_off = 123;
constexpr std::uint16_t block_redstone_lamp_on = 124;

constexpr std::int64_t water_tick_delay = 5;
constexpr std::int64_t lava_tick_delay = 30;
constexpr std::int64_t redstone_torch_tick_delay = 2;
constexpr std::int64_t button_tick_delay = 20;
constexpr std::int64_t pressure_plate_tick_delay = 20;

struct scheduled_tick {
    std::int32_t x{0};
    std::int32_t y{0};
    std::int32_t z{0};
    std::uint16_t block_id{0};
    std::int64_t scheduled_time{0};
    std::uint64_t seq{0};
};

struct scheduled_tick_key {
    std::int32_t x{0};
    std::int32_t y{0};
    std::int32_t z{0};
    std::uint16_t block_id{0};

    bool operator==(const scheduled_tick_key& o) const noexcept {
        return x == o.x && y == o.y && z == o.z && block_id == o.block_id;
    }
};

struct scheduled_tick_key_hash {
    std::size_t operator()(const scheduled_tick_key& k) const noexcept {
        std::uint64_t h = static_cast<std::uint64_t>(static_cast<std::uint32_t>(k.x)) * 0x9e3779b97f4a7c15ULL;
        h ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(k.y)) * 0xbf58476d1ce4e5b9ULL;
        h ^= static_cast<std::uint64_t>(static_cast<std::uint32_t>(k.z)) * 0x94d049bb133111ebULL;
        h ^= static_cast<std::uint64_t>(k.block_id) * 0x2545f4914f6cdd1dULL;
        return static_cast<std::size_t>(h ^ (h >> 32));
    }
};

struct scheduled_tick_compare {
    bool operator()(const scheduled_tick& a, const scheduled_tick& b) const noexcept {
        if (a.scheduled_time != b.scheduled_time) {
            return a.scheduled_time > b.scheduled_time;
        }
        return a.seq > b.seq;
    }
};

// Min-heap FIFO tick scheduler with O(1) deduplication for pending (x, y, z, block_id) entries.
class block_tick_scheduler {
public:
    void schedule(std::int32_t x, std::int32_t y, std::int32_t z,
                  std::uint16_t block_id, std::int64_t delay_ticks);

    // Advances internal tick counter by 1 and executes all due fluid/redstone ticks.
    // Returns the number of ticks executed during this step.
    std::size_t tick(world_cache& world);

    [[nodiscard]] std::int64_t current_tick() const noexcept { return current_tick_; }
    [[nodiscard]] std::size_t pending_count() const noexcept { return queue_.size(); }
    void clear() noexcept {
        while (!queue_.empty()) {
            queue_.pop();
        }
        pending_.clear();
        next_seq_ = 0;
    }

private:
    std::int64_t current_tick_{0};
    std::uint64_t next_seq_{0};
    std::priority_queue<scheduled_tick, std::vector<scheduled_tick>, scheduled_tick_compare> queue_;
    std::unordered_set<scheduled_tick_key, scheduled_tick_key_hash> pending_;
};

// Returns true if block_id is flowing or still water.
[[nodiscard]] bool is_water_block(std::uint16_t block_id) noexcept;
// Returns true if block_id is flowing or still lava.
[[nodiscard]] bool is_lava_block(std::uint16_t block_id) noexcept;
// Returns true if block_id is water or lava.
[[nodiscard]] bool is_fluid_block(std::uint16_t block_id) noexcept;

// Executes one vanilla-like fluid flow step at (x, y, z).
// Enqueues follow-up ticks into scheduler when provided.
// Returns true if any block in world was modified.
bool step_fluid_tick(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z,
                     block_tick_scheduler* scheduler = nullptr);

// Computes incoming redstone signal (0..15) at a wire block (x, y, z).
[[nodiscard]] std::uint8_t compute_wire_power(const world_cache& world,
                                              std::int32_t x, std::int32_t y, std::int32_t z) noexcept;

// Propagates redstone power across connected wire blocks via BFS from (start_x, start_y, start_z).
// Returns the number of wire blocks whose metadata changed.
std::size_t propagate_redstone_network(world_cache& world,
                                       std::int32_t start_x, std::int32_t start_y, std::int32_t start_z);

// Executes one redstone torch update at (x, y, z).
// Returns true if the torch toggled between lit (76) and unlit (75).
bool step_redstone_torch(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z);
// Executes one redstone repeater update (93/94) based on input behind facing.
bool step_redstone_repeater(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z);

// Activates a stone button (77), setting bit 0x08 and scheduling reset after 20 ticks.
bool activate_button(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z,
                     block_tick_scheduler* scheduler = nullptr);
// Resets an active stone button (77) back to unpressed.
bool step_button_tick(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z);
// Updates a pressure plate (70/72) based on whether an entity stands on it.
bool step_pressure_plate_tick(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z,
                              bool entity_on_plate, block_tick_scheduler* scheduler = nullptr);
// Skips night (12541..23458) to morning (0) when no hostile mobs are nearby.
bool try_sleep_in_bed(std::int64_t& world_time, bool hostile_nearby) noexcept;
// Executes one piston update (29 sticky / 33 normal). Pushes up to 12 blocks
// when powered and retracts (pulling 1 block for sticky) when unpowered.
bool step_piston(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z);

// Detonates TNT around (cx, cy, cz), clearing non-bedrock/non-obsidian blocks in radius.
// Returns the number of blocks destroyed.
std::size_t detonate_tnt(world_cache& world, std::int32_t cx, std::int32_t cy, std::int32_t cz,
                         int radius = 3);

// Cycles a note block (25) pitch index (0..24) and returns the new note index.
std::uint8_t cycle_note_block(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z);

// Computes vanilla MC 1.2.5 note block frequency in Hz (F#3 = 185 Hz at note 0).
[[nodiscard]] float note_block_pitch_hz(std::uint8_t note_index) noexcept;

// Triggers a dispenser (23) facing (2=-Z, 3=+Z, 4=-X, 5=+X). Spawns an arrow when ammo_item_id == 262.
bool trigger_dispenser(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z,
                       std::uint8_t facing, std::int16_t ammo_item_id,
                       projectile_manager* projectiles = nullptr);


// Checks quasi-connectivity / vertical power (direct power or block above powered)
// for pistons (29/33) and dispensers (23).
[[nodiscard]] bool is_block_quasi_powered(const world_cache& world,
                                          std::int32_t x, std::int32_t y, std::int32_t z) noexcept;

// Executes a random block tick for wheat (59), sugarcane (83), mushrooms (39/40),
// saplings (6), and grass spread (2). Returns true if the world changed.
bool step_random_block_tick(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z,
                            rng::java_random& rng);

// Inserts an Eye of Ender into an End portal frame (120) at (x, y, z).
// When all 12 frames of the 3x3 ring hold an eye (bit 0x04), fills center with portal (119).
bool step_redstone_lamp(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z);
// Drops sand (12), gravel (13), or dragon egg (122) down to the first solid support.
bool step_falling_block(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z);
bool try_activate_end_portal(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z);

// Chargeable bow (261) helpers scaling arrow speed and base damage from draw duration (ticks).
[[nodiscard]] float charge_bow_velocity(int draw_ticks) noexcept;
[[nodiscard]] int charge_bow_damage(int draw_ticks) noexcept;

// Bucket (325 empty, 326 water, 327 lava) interaction at (x, y, z).
// Returns the resulting bucket item ID (325/326/327) on success, or -1 if no action occurred.
[[nodiscard]] std::int16_t try_use_bucket(world_cache& world,
                                          std::int32_t x, std::int32_t y, std::int32_t z,
                                          std::int16_t bucket_item_id);

// Flint & steel (259) ignites TNT (46) or places fire (51) at (x, y, z).
// Returns true if TNT was ignited, fire was placed, or a Nether portal activated.
bool try_use_flint_and_steel(world_cache& world, std::int32_t x, std::int32_t y, std::int32_t z);

// Fishing rod (346) bobber state with simple gravity/buoyancy and catch timer.
struct fishing_bobber {
    double x{0.0};
    double y{0.0};
    double z{0.0};
    double vy{0.0};
    bool in_water{false};
    int ticks_until_bite{100};
    bool bite_ready{false};

    void tick(const world_cache& world, rng::java_random& rng) noexcept;
};

}  // namespace mc125::world
