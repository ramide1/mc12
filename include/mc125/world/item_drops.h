#pragma once

#include "mc125/world/chunk.h"
#include "mc125/world/entity_tracker.h"
#include "mc125/world/inventory.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace mc125::world {

// Dropped item entity for singleplayer physics, pickup, and rendering.
struct item_drop {
    std::int32_t entity_id{0};
    std::int16_t item_id{0};
    std::uint8_t count{1};
    std::int16_t damage{0};
    double x{0.0};
    double y{0.0};
    double z{0.0};
    double vx{0.0};
    double vy{0.0};
    double vz{0.0};
    int age_ticks{0};
    int pickup_delay_ticks{10};
};

class item_drop_manager {
public:
    static constexpr int default_pickup_delay = 10;
    static constexpr int max_age_ticks = 6000;

    std::int32_t spawn(double x, double y, double z,
                       std::int16_t item_id, std::uint8_t count = 1,
                       std::int16_t damage = 0);

    // Advances physics (gravity, floor collision, drag), age, and despawn for 1 game tick.
    void tick(const world_cache& world);

    // Picks up eligible drops within radius of (px, py, pz) into hotbar.
    // Returns the number of drops collected or merged.
    std::size_t collect_near(double px, double py, double pz, double radius, hotbar& hb);

    // Mirrors active drops as entity_kind::pickup into tracker for 3D rendering.
    void sync_to_tracker(entity_tracker& tracker) const;

    [[nodiscard]] const std::vector<item_drop>& all() const noexcept { return drops_; }
    [[nodiscard]] bool empty() const noexcept { return drops_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return drops_.size(); }

private:
    std::int32_t next_id_{10000};
    std::vector<item_drop> drops_;
};

}  // namespace mc125::world
