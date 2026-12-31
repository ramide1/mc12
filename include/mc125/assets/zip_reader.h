#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace mc125::assets {

struct zip_entry {
    std::string name;
    std::uint16_t compression_method{0};
    std::uint32_t crc32{0};
    std::uint32_t compressed_size{0};
    std::uint32_t uncompressed_size{0};
    std::uint32_t local_header_offset{0};
};

// Clean-room minimal ZIP reader supporting Stored (0) and Deflate (8) via zlib.
// Designed for vanilla MC 1.2.5 texture packs (.zip) and resource archives.
class zip_reader {
public:
    [[nodiscard]] static std::optional<zip_reader> parse(std::vector<std::uint8_t> archive_bytes);
    [[nodiscard]] static std::optional<zip_reader> open_file(const std::string& path);

    [[nodiscard]] bool has_entry(const std::string& name) const noexcept;
    [[nodiscard]] std::vector<std::string> list_entries() const;
    [[nodiscard]] std::optional<std::vector<std::uint8_t>> read_entry(const std::string& name) const;
    [[nodiscard]] std::optional<std::string> read_text(const std::string& name) const;

private:
    explicit zip_reader(std::vector<std::uint8_t> bytes) noexcept
        : bytes_(std::move(bytes)) {}

    std::vector<std::uint8_t> bytes_;
    std::map<std::string, zip_entry> entries_;
};

}  // namespace mc125::assets
