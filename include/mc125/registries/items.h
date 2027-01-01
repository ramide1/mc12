#pragma once

#include <cstdint>
#include <string_view>

namespace mc125::registries {

enum class item_category : std::uint8_t {
    misc = 0,
    tool = 1,
    weapon = 2,
    armor = 3,
    food = 4,
    material = 5,
    potion = 6,
    record = 7,
};

struct item_info {
    std::int16_t id{0};
    std::string_view name;
    std::uint8_t max_stack_size{64};
    std::int16_t max_damage{0};
    item_category category{item_category::misc};

    [[nodiscard]] constexpr bool is_damageable() const noexcept { return max_damage > 0; }
};

// Returns static clean-room metadata for vanilla MC 1.2.5 item IDs (256..385, 2256..2266).
[[nodiscard]] const item_info& get_item_info(std::int16_t item_id) noexcept;
[[nodiscard]] bool is_valid_vanilla_item_id(std::int16_t item_id) noexcept;
[[nodiscard]] std::size_t vanilla_item_count() noexcept;

}  // namespace mc125::registries
