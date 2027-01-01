#pragma once

#include "mc125/protocol/protocol_29.h"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>

namespace mc125::world {

constexpr std::size_t section_size = 16U;
constexpr std::size_t section_block_count = 4096U;
constexpr std::size_t section_nibble_bytes = 2048U;
constexpr std::size_t chunk_section_count = 16U;
constexpr std::size_t chunk_biome_bytes = 256U;

struct chunk_section {
    std::array<std::uint8_t, section_block_count> blocks{};
    std::array<std::uint8_t, section_nibble_bytes> metadata{};
    std::array<std::uint8_t, section_nibble_bytes> block_light{};
    std::array<std::uint8_t, section_nibble_bytes> sky_light{};
    std::array<std::uint8_t, section_nibble_bytes> add{};
    bool has_add{false};

    [[nodiscard]] std::uint16_t get_block_id(int x, int y, int z) const noexcept;
    void set_block_id(int x, int y, int z, std::uint16_t block_id) noexcept;
    [[nodiscard]] std::uint8_t get_metadata(int x, int y, int z) const noexcept;
    void set_metadata(int x, int y, int z, std::uint8_t meta) noexcept;
    [[nodiscard]] std::uint8_t get_block_light(int x, int y, int z) const noexcept;
    void set_block_light(int x, int y, int z, std::uint8_t value) noexcept;
    [[nodiscard]] std::uint8_t get_sky_light(int x, int y, int z) const noexcept;
    void set_sky_light(int x, int y, int z, std::uint8_t value) noexcept;
    [[nodiscard]] bool is_empty() const noexcept;

private:
    static std::size_t block_index(int x, int y, int z) noexcept {
        return (static_cast<std::size_t>(y) << 8U) |
               (static_cast<std::size_t>(z) << 4U) |
               static_cast<std::size_t>(x);
    }
    static std::uint8_t read_nibble(const std::array<std::uint8_t, section_nibble_bytes>& arr,
                                    std::size_t idx) noexcept;
    static void write_nibble(std::array<std::uint8_t, section_nibble_bytes>& arr,
                             std::size_t idx, std::uint8_t value) noexcept;
};

struct chunk_column {
    std::int32_t x{0};
    std::int32_t z{0};
    std::array<std::optional<chunk_section>, chunk_section_count> sections{};
    std::array<std::uint8_t, chunk_biome_bytes> biomes{};

    [[nodiscard]] bool apply_map_chunk(const protocol::pkt_map_chunk& pkt,
                                       const std::vector<std::uint8_t>& inflated_bytes);
    [[nodiscard]] std::uint16_t get_block_id(int local_x, int y, int local_z) const noexcept;
    [[nodiscard]] std::uint8_t get_metadata(int local_x, int y, int local_z) const noexcept;
    [[nodiscard]] std::uint8_t get_block_light(int local_x, int y, int local_z) const noexcept;
    [[nodiscard]] std::uint8_t get_sky_light(int local_x, int y, int local_z) const noexcept;
    void set_block_light(int local_x, int y, int local_z, std::uint8_t value);
    void set_sky_light(int local_x, int y, int local_z, std::uint8_t value);
    void set_block(int local_x, int y, int local_z, std::uint16_t block_id, std::uint8_t meta);
    [[nodiscard]] std::uint8_t get_biome(int local_x, int local_z) const noexcept;
};

class world_cache {
public:
    void apply_pre_chunk(const protocol::pkt_pre_chunk& pkt);
    [[nodiscard]] bool apply_map_chunk(const protocol::pkt_map_chunk& pkt,
                                       const std::vector<std::uint8_t>& inflated_bytes);
    void apply_multi_block_change(const protocol::pkt_multi_block_change& pkt);
    void apply_block_change(const protocol::pkt_block_change& pkt);
    void set_block(std::int32_t wx, std::int32_t wy, std::int32_t wz,
                   std::uint16_t block_id, std::uint8_t meta);

    [[nodiscard]] const chunk_column* find_chunk(std::int32_t chunk_x, std::int32_t chunk_z) const noexcept;
    [[nodiscard]] std::uint16_t get_block_id(std::int32_t wx, std::int32_t wy, std::int32_t wz) const noexcept;
    [[nodiscard]] std::uint8_t get_metadata(std::int32_t wx, std::int32_t wy, std::int32_t wz) const noexcept;
    [[nodiscard]] std::uint8_t get_block_light(std::int32_t wx, std::int32_t wy, std::int32_t wz) const noexcept;
    [[nodiscard]] std::uint8_t get_sky_light(std::int32_t wx, std::int32_t wy, std::int32_t wz) const noexcept;
    void set_block_light(std::int32_t wx, std::int32_t wy, std::int32_t wz, std::uint8_t value);
    void set_sky_light(std::int32_t wx, std::int32_t wy, std::int32_t wz, std::uint8_t value);
    // Recomputes local block_light and sky_light around (wx, wy, wz) via 2-phase BFS.
    void relight_block(std::int32_t wx, std::int32_t wy, std::int32_t wz);
    [[nodiscard]] std::size_t loaded_chunk_count() const noexcept { return chunks_.size(); }

private:
    std::map<std::pair<std::int32_t, std::int32_t>, chunk_column> chunks_;
};

}  // namespace mc125::world
