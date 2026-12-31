#pragma once

#include "mc125/nbt/nbt.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mc125::storage {

constexpr std::size_t anvil_sector_bytes = 4096U;
constexpr std::size_t anvil_region_dim = 32U;
constexpr std::size_t anvil_chunk_slots = anvil_region_dim * anvil_region_dim;

struct chunk_location {
    std::uint32_t offset_sectors{0};
    std::uint8_t sector_count{0};
    std::uint32_t timestamp{0};

    [[nodiscard]] bool exists() const noexcept {
        return offset_sectors != 0U && sector_count != 0U;
    }
};

class anvil_region {
public:
    anvil_region() = default;

    [[nodiscard]] static std::optional<anvil_region> parse(const std::vector<std::uint8_t>& file_bytes);
    [[nodiscard]] static std::optional<anvil_region> load_file(const std::string& path);

    [[nodiscard]] bool set_chunk_nbt(int local_x, int local_z, const nbt::named_tag& chunk_nbt,
                                     std::uint32_t timestamp = 0);
    [[nodiscard]] std::optional<nbt::named_tag> get_chunk_nbt(int local_x, int local_z) const;
    [[nodiscard]] bool has_chunk(int local_x, int local_z) const noexcept;
    [[nodiscard]] chunk_location get_location(int local_x, int local_z) const noexcept;

    [[nodiscard]] std::optional<std::vector<std::uint8_t>> serialize() const;
    [[nodiscard]] bool save_file(const std::string& path) const;

private:
    static bool valid_coord(int local_x, int local_z) noexcept {
        return local_x >= 0 && local_x < 32 && local_z >= 0 && local_z < 32;
    }
    static std::size_t slot_index(int local_x, int local_z) noexcept {
        return static_cast<std::size_t>(local_x) + static_cast<std::size_t>(local_z) * anvil_region_dim;
    }

    struct stored_chunk {
        std::uint32_t timestamp{0};
        std::uint8_t compression_type{2};  // 1 = gzip, 2 = zlib
        std::vector<std::uint8_t> compressed_payload;
    };

    std::array<chunk_location, anvil_chunk_slots> locations_{};
    std::array<std::optional<stored_chunk>, anvil_chunk_slots> chunks_{};
};

}  // namespace mc125::storage
