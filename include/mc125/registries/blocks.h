#pragma once

#include <cstdint>
#include <string_view>

namespace mc125::registries {

enum class block_render_shape : std::uint8_t {
    none = 0,
    full_cube = 1,
    cross = 2,
    liquid = 3,
    custom = 4
};

struct block_info {
    std::uint8_t id{0};
    std::string_view name;
    bool solid{false};
    bool opaque{false};
    std::uint8_t light_opacity{0};
    std::uint8_t light_emission{0};
    block_render_shape shape{block_render_shape::none};
};

// Returns static clean-room metadata for vanilla MC 1.2.5 block IDs (0..122).
[[nodiscard]] const block_info& get_block_info(std::uint16_t block_id) noexcept;
[[nodiscard]] bool is_valid_vanilla_block_id(std::uint16_t block_id) noexcept;

}  // namespace mc125::registries
