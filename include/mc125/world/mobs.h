#pragma once

#include "mc125/rng/java_random.h"
#include "mc125/world/chunk.h"
#include "mc125/world/entity_tracker.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace mc125::world {

enum class mob_type : std::uint8_t {
    pig = 90,
    sheep = 91,
    cow = 92,
    chicken = 93,
};

struct passive_mob {
    std::int32_t entity_id{0};
    mob_type type{mob_type::pig};
    double x{0.0};
    double y{0.0};
    double z{0.0};
    double vx{0.0};
    double vy{0.0};
    double vz{0.0};
    float yaw_deg{0.0F};
    std::int16_t health{10};
    int wander_ticks_left{0};
};

// Lightweight clean-room passive mob manager with deterministic Java-RNG wander AI.
class mob_manager {
public:
    explicit mob_manager(std::int64_t seed = 0) : rng_(seed) {}

    std::int32_t spawn(mob_type type, double x, double y, double z);
    void tick(const world_cache& world);
    [[nodiscard]] bool damage(std::int32_t entity_id, std::int16_t amount);
    void sync_to_tracker(entity_tracker& tracker) const;

    [[nodiscard]] const std::vector<passive_mob>& all() const noexcept { return mobs_; }
    [[nodiscard]] std::size_t size() const noexcept { return mobs_.size(); }
    [[nodiscard]] bool empty() const noexcept { return mobs_.empty(); }

private:
    rng::java_random rng_;
    std::int32_t next_id_{20000};
    std::vector<passive_mob> mobs_;
};

}  // namespace mc125::world
