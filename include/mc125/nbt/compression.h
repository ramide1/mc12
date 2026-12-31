#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace mc125::nbt {

enum class compression_format {
    gzip,
    zlib
};

[[nodiscard]] std::optional<std::vector<std::uint8_t>> compress_bytes(
    const std::vector<std::uint8_t>& input,
    compression_format format);

[[nodiscard]] std::optional<std::vector<std::uint8_t>> decompress_bytes(
    const std::uint8_t* data,
    std::size_t size,
    compression_format format,
    std::size_t max_output_bytes = 64U * 1024U * 1024U);

[[nodiscard]] std::optional<std::vector<std::uint8_t>> decompress_bytes(
    const std::vector<std::uint8_t>& input,
    compression_format format,
    std::size_t max_output_bytes = 64U * 1024U * 1024U);

}  // namespace mc125::nbt
