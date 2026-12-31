#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>

namespace mc125::world {

enum class entity_kind : std::uint8_t {
    player = 0,
    mob = 1,
    pickup = 2,
    object = 3,
    painting = 4,
    exp_orb = 5
};

struct tracked_entity {
    std::int32_t entity_id{0};
    entity_kind kind{entity_kind::mob};
    std::string name;
    std::int8_t mob_type{0};
    std::int16_t item_id{-1};
    std::int8_t item_count{0};
    std::int16_t item_damage{0};
    std::int32_t raw_x{0};  // MC 1.2.5 fixed-point (world * 32)
    std::int32_t raw_y{0};
    std::int32_t raw_z{0};
    std::int8_t yaw{0};
    std::int8_t pitch{0};
    std::int8_t head_yaw{0};
    std::int32_t vehicle_id{-1};
    std::int16_t vx{0};
    std::int16_t vy{0};
    std::int16_t vz{0};

    [[nodiscard]] double x() const noexcept { return static_cast<double>(raw_x) / 32.0; }
    [[nodiscard]] double y() const noexcept { return static_cast<double>(raw_y) / 32.0; }
    [[nodiscard]] double z() const noexcept { return static_cast<double>(raw_z) / 32.0; }
};

class entity_tracker {
public:
    void upsert(tracked_entity entity) {
        entities_[entity.entity_id] = std::move(entity);
    }

    void remove(std::int32_t entity_id) {
        entities_.erase(entity_id);
    }

    void apply_relative_move(std::int32_t entity_id,
                             std::int8_t dx, std::int8_t dy, std::int8_t dz) noexcept {
        const auto it = entities_.find(entity_id);
        if (it == entities_.end()) return;
        it->second.raw_x += dx;
        it->second.raw_y += dy;
        it->second.raw_z += dz;
    }

    void apply_look(std::int32_t entity_id, std::int8_t yaw, std::int8_t pitch) noexcept {
        const auto it = entities_.find(entity_id);
        if (it == entities_.end()) return;
        it->second.yaw = yaw;
        it->second.pitch = pitch;
    }

    void apply_teleport(std::int32_t entity_id,
                        std::int32_t raw_x, std::int32_t raw_y, std::int32_t raw_z,
                        std::int8_t yaw, std::int8_t pitch) noexcept {
        const auto it = entities_.find(entity_id);
        if (it == entities_.end()) return;
        it->second.raw_x = raw_x;
        it->second.raw_y = raw_y;
        it->second.raw_z = raw_z;
        it->second.yaw = yaw;
        it->second.pitch = pitch;
    }

    void apply_head_look(std::int32_t entity_id, std::int8_t head_yaw) noexcept {
        const auto it = entities_.find(entity_id);
        if (it == entities_.end()) return;
        it->second.head_yaw = head_yaw;
    }

    void apply_attach(std::int32_t entity_id, std::int32_t vehicle_id) noexcept {
        const auto it = entities_.find(entity_id);
        if (it == entities_.end()) return;
        it->second.vehicle_id = vehicle_id;
    }

    void apply_velocity(std::int32_t entity_id,
                        std::int16_t vx, std::int16_t vy, std::int16_t vz) noexcept {
        const auto it = entities_.find(entity_id);
        if (it == entities_.end()) return;
        it->second.vx = vx;
        it->second.vy = vy;
        it->second.vz = vz;
    }

    [[nodiscard]] const tracked_entity* find(std::int32_t entity_id) const noexcept {
        const auto it = entities_.find(entity_id);
        return (it == entities_.end()) ? nullptr : &it->second;
    }

    [[nodiscard]] std::size_t size() const noexcept { return entities_.size(); }
    [[nodiscard]] const std::unordered_map<std::int32_t, tracked_entity>& all() const noexcept {
        return entities_;
    }
    void clear() noexcept { entities_.clear(); }

private:
    std::unordered_map<std::int32_t, tracked_entity> entities_;
};

}  // namespace mc125::world
