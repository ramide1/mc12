#pragma once

#include "mc125/world/chunk.h"
#include "mc125/world/furnace.h"
#include "mc125/world/inventory.h"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <tuple>

namespace mc125::world {

// Vanilla MC 1.2.5 single chest container (27 slots).
struct chest_state {
    std::array<item_stack, 27> slots{};
};

// Minimal clean-room single-player world manager for vanilla MC 1.2.5 (Anvil 19133).
class local_world {
public:
    local_world() = default;

    void set_name(std::string name) { level_name_ = std::move(name); }
    void set_seed(std::int64_t seed) noexcept { seed_ = seed; }
    void set_spawn(std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
        spawn_x_ = x;
        spawn_y_ = y;
        spawn_z_ = z;
    }

    // Generates a classic superflat chunk (bedrock y=0, dirt y=1..2, grass y=3, sky_light=15 above).
    void generate_flat_chunk(std::int32_t chunk_x, std::int32_t chunk_z);

    // Generates a deterministic procedural terrain chunk using java_random seeded from world seed.
    void generate_terrain_chunk(std::int32_t chunk_x, std::int32_t chunk_z);
    // Generates a clean-room Nether (dim -1) chunk with bedrock floor/ceiling, netherrack, lava, and glowstone.
    void generate_nether_chunk(std::int32_t chunk_x, std::int32_t chunk_z);
    // Generates a clean-room End (dim 1) island chunk using end stone (121).
    void generate_end_chunk(std::int32_t chunk_x, std::int32_t chunk_z);

    // Loads or saves vanilla MC 1.2.5 level.dat (gzipped NBT with version=19133).
    [[nodiscard]] bool save_level_dat(const std::string& world_dir) const;
    [[nodiscard]] bool load_level_dat(const std::string& world_dir);

    // Persists or loads a chunk column inside <world_dir>/region/r.<rx>.<rz>.mca.
    [[nodiscard]] bool save_chunk_anvil(const std::string& world_dir,
                                        std::int32_t chunk_x,
                                        std::int32_t chunk_z) const;
    [[nodiscard]] bool load_chunk_anvil(const std::string& world_dir,
                                        std::int32_t chunk_x,
                                        std::int32_t chunk_z);

    [[nodiscard]] const std::string& name() const noexcept { return level_name_; }
    [[nodiscard]] std::int64_t seed() const noexcept { return seed_; }
    [[nodiscard]] std::int32_t spawn_x() const noexcept { return spawn_x_; }
    [[nodiscard]] std::int32_t spawn_y() const noexcept { return spawn_y_; }
    [[nodiscard]] std::int32_t spawn_z() const noexcept { return spawn_z_; }
    [[nodiscard]] std::int64_t time() const noexcept { return world_time_; }
    void advance_time(std::int64_t ticks = 1) noexcept { world_time_ += ticks; }
    void set_time(std::int64_t ticks) noexcept { world_time_ = ticks; }

    void set_player_pos(double x, double y, double z) noexcept {
        player_x_ = x;
        player_y_ = y;
        player_z_ = z;
        has_player_pos_ = true;
    }
    [[nodiscard]] bool has_player_pos() const noexcept { return has_player_pos_; }
    [[nodiscard]] double player_x() const noexcept { return player_x_; }
    [[nodiscard]] double player_y() const noexcept { return player_y_; }
    [[nodiscard]] double player_z() const noexcept { return player_z_; }
    [[nodiscard]] hotbar& player_hotbar() noexcept { return hotbar_; }
    [[nodiscard]] const hotbar& player_hotbar() const noexcept { return hotbar_; }
    using furnace_key = std::tuple<std::int32_t, std::int32_t, std::int32_t>;
    [[nodiscard]] std::map<furnace_key, furnace_state>& furnaces() noexcept { return furnaces_; }
    [[nodiscard]] const std::map<furnace_key, furnace_state>& furnaces() const noexcept { return furnaces_; }
    [[nodiscard]] std::map<furnace_key, chest_state>& chests() noexcept { return chests_; }
    [[nodiscard]] const std::map<furnace_key, chest_state>& chests() const noexcept { return chests_; }

    [[nodiscard]] world_cache& world() noexcept { return world_; }
    [[nodiscard]] const world_cache& world() const noexcept { return world_; }

private:
    std::string level_name_{"New World"};
    std::int64_t seed_{0};
    std::int64_t world_time_{6000};
    std::int32_t spawn_x_{0};
    std::int32_t spawn_y_{5};
    std::int32_t spawn_z_{0};
    double player_x_{0.0};
    double player_y_{0.0};
    double player_z_{0.0};
    bool has_player_pos_{false};
    hotbar hotbar_;
    std::map<furnace_key, furnace_state> furnaces_;
    std::map<furnace_key, chest_state> chests_;
    world_cache world_;
};

}  // namespace mc125::world
