#include "mc125/storage/anvil_region.h"

#include "mc125/core/binary_io.h"
#include "mc125/nbt/compression.h"

#include <fstream>
#include <iterator>

namespace mc125::storage {

namespace {

std::uint32_t read_u32_be(const std::uint8_t* p) noexcept {
    return (static_cast<std::uint32_t>(p[0]) << 24U) |
           (static_cast<std::uint32_t>(p[1]) << 16U) |
           (static_cast<std::uint32_t>(p[2]) << 8U) |
           static_cast<std::uint32_t>(p[3]);
}

void write_u32_be(std::uint8_t* p, std::uint32_t v) noexcept {
    p[0] = static_cast<std::uint8_t>((v >> 24U) & 0xFFU);
    p[1] = static_cast<std::uint8_t>((v >> 16U) & 0xFFU);
    p[2] = static_cast<std::uint8_t>((v >> 8U) & 0xFFU);
    p[3] = static_cast<std::uint8_t>(v & 0xFFU);
}

}  // namespace

std::optional<anvil_region> anvil_region::parse(const std::vector<std::uint8_t>& file_bytes) {
    if (file_bytes.size() < 2U * anvil_sector_bytes) {
        return std::nullopt;
    }

    anvil_region region;
    for (std::size_t i = 0; i < anvil_chunk_slots; ++i) {
        const std::size_t loc_off = i * 4U;
        const std::uint32_t offset =
            (static_cast<std::uint32_t>(file_bytes[loc_off]) << 16U) |
            (static_cast<std::uint32_t>(file_bytes[loc_off + 1]) << 8U) |
            static_cast<std::uint32_t>(file_bytes[loc_off + 2]);
        const std::uint8_t count = file_bytes[loc_off + 3];
        const std::uint32_t ts = read_u32_be(&file_bytes[anvil_sector_bytes + loc_off]);

        region.locations_[i] = chunk_location{offset, count, ts};
        if (offset == 0U || count == 0U) {
            continue;
        }
        if (offset < 2U) {
            return std::nullopt;
        }
        const std::size_t byte_off = static_cast<std::size_t>(offset) * anvil_sector_bytes;
        const std::size_t sector_span = static_cast<std::size_t>(count) * anvil_sector_bytes;
        if (byte_off > file_bytes.size() || sector_span > file_bytes.size() - byte_off ||
            sector_span < 5U) {
            return std::nullopt;
        }

        const std::uint32_t chunk_len = read_u32_be(&file_bytes[byte_off]);
        const std::uint8_t comp_type = file_bytes[byte_off + 4];
        if (chunk_len < 1U || static_cast<std::size_t>(chunk_len) > sector_span - 4U) {
            return std::nullopt;
        }
        if (comp_type != 1U && comp_type != 2U) {
            return std::nullopt;
        }

        const std::size_t payload_len = static_cast<std::size_t>(chunk_len) - 1U;
        const std::uint8_t* payload_ptr = &file_bytes[byte_off + 5U];
        region.chunks_[i] = stored_chunk{
            ts, comp_type, std::vector<std::uint8_t>(payload_ptr, payload_ptr + payload_len)};
    }

    return region;
}

std::optional<anvil_region> anvil_region::load_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        return std::nullopt;
    }
    const std::vector<std::uint8_t> bytes(
        (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return parse(bytes);
}

bool anvil_region::set_chunk_nbt(int local_x, int local_z, const nbt::named_tag& chunk_nbt,
                                 std::uint32_t timestamp) {
    if (!valid_coord(local_x, local_z)) {
        return false;
    }
    const auto raw = nbt::encode_nbt(chunk_nbt);
    if (!raw) {
        return false;
    }
    const auto compressed = nbt::compress_bytes(*raw, nbt::compression_format::zlib);
    if (!compressed) {
        return false;
    }

    const std::size_t idx = slot_index(local_x, local_z);
    chunks_[idx] = stored_chunk{timestamp, 2U, *compressed};
    locations_[idx].timestamp = timestamp;
    locations_[idx].sector_count = 1U;  // real offset/count assigned in serialize()
    locations_[idx].offset_sectors = 2U;
    return true;
}

std::optional<nbt::named_tag> anvil_region::get_chunk_nbt(int local_x, int local_z) const {
    if (!valid_coord(local_x, local_z)) {
        return std::nullopt;
    }
    const std::size_t idx = slot_index(local_x, local_z);
    if (!chunks_[idx].has_value()) {
        return std::nullopt;
    }
    const auto& chunk = *chunks_[idx];
    const auto fmt = (chunk.compression_type == 1U) ? nbt::compression_format::gzip
                                                    : nbt::compression_format::zlib;
    const auto raw = nbt::decompress_bytes(chunk.compressed_payload, fmt);
    if (!raw) {
        return std::nullopt;
    }
    return nbt::decode_nbt(*raw);
}

bool anvil_region::has_chunk(int local_x, int local_z) const noexcept {
    if (!valid_coord(local_x, local_z)) {
        return false;
    }
    return chunks_[slot_index(local_x, local_z)].has_value();
}

chunk_location anvil_region::get_location(int local_x, int local_z) const noexcept {
    if (!valid_coord(local_x, local_z)) {
        return chunk_location{};
    }
    return locations_[slot_index(local_x, local_z)];
}

std::optional<std::vector<std::uint8_t>> anvil_region::serialize() const {
    std::vector<std::uint8_t> out(2U * anvil_sector_bytes, 0U);
    std::uint32_t next_sector = 2U;

    for (std::size_t i = 0; i < anvil_chunk_slots; ++i) {
        if (!chunks_[i].has_value()) {
            continue;
        }
        const auto& chunk = *chunks_[i];
        const std::size_t record_len = 5U + chunk.compressed_payload.size();
        const std::size_t sectors_needed =
            (record_len + anvil_sector_bytes - 1U) / anvil_sector_bytes;
        if (sectors_needed == 0U || sectors_needed > 255U || next_sector > 0x00FFFFFFU) {
            return std::nullopt;
        }

        const std::size_t loc_off = i * 4U;
        out[loc_off] = static_cast<std::uint8_t>((next_sector >> 16U) & 0xFFU);
        out[loc_off + 1] = static_cast<std::uint8_t>((next_sector >> 8U) & 0xFFU);
        out[loc_off + 2] = static_cast<std::uint8_t>(next_sector & 0xFFU);
        out[loc_off + 3] = static_cast<std::uint8_t>(sectors_needed);
        write_u32_be(&out[anvil_sector_bytes + loc_off], chunk.timestamp);

        const std::size_t byte_off = static_cast<std::size_t>(next_sector) * anvil_sector_bytes;
        out.resize(byte_off + sectors_needed * anvil_sector_bytes, 0U);
        write_u32_be(&out[byte_off], static_cast<std::uint32_t>(chunk.compressed_payload.size() + 1U));
        out[byte_off + 4] = chunk.compression_type;
        std::copy(chunk.compressed_payload.begin(), chunk.compressed_payload.end(),
                  out.begin() + static_cast<std::ptrdiff_t>(byte_off + 5U));

        next_sector += static_cast<std::uint32_t>(sectors_needed);
    }

    return out;
}

bool anvil_region::save_file(const std::string& path) const {
    const auto bytes = serialize();
    if (!bytes) {
        return false;
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    out.write(reinterpret_cast<const char*>(bytes->data()),
              static_cast<std::streamsize>(bytes->size()));
    return out.good();
}

}  // namespace mc125::storage
