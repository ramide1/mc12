#include "mc125/assets/zip_reader.h"

#include <zlib.h>

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <limits>

namespace mc125::assets {

namespace {

constexpr std::uint32_t sig_local_file_header = 0x04034B50U;
constexpr std::uint32_t sig_central_dir_header = 0x02014B50U;
constexpr std::uint32_t sig_end_of_central_dir = 0x06054B50U;

std::uint16_t read_u16_le(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(p[0]) |
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[1]) << 8U));
}

std::uint32_t read_u32_le(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

std::optional<std::vector<std::uint8_t>> inflate_raw_deflate(
    const std::uint8_t* src,
    std::size_t src_len,
    std::size_t max_output_bytes) {
    if (src_len > std::numeric_limits<uInt>::max()) {
        return std::nullopt;
    }

    z_stream stream{};
    if (inflateInit2(&stream, -15) != Z_OK) {
        return std::nullopt;
    }

    stream.next_in = const_cast<Bytef*>(reinterpret_cast<const Bytef*>(src));
    stream.avail_in = static_cast<uInt>(src_len);

    std::vector<std::uint8_t> out;
    std::array<std::uint8_t, 16384> chunk{};

    int status = Z_OK;
    do {
        stream.next_out = chunk.data();
        stream.avail_out = static_cast<uInt>(chunk.size());
        status = inflate(&stream, Z_NO_FLUSH);
        if (status != Z_OK && status != Z_STREAM_END) {
            inflateEnd(&stream);
            return std::nullopt;
        }
        const std::size_t produced = chunk.size() - stream.avail_out;
        if (out.size() + produced > max_output_bytes) {
            inflateEnd(&stream);
            return std::nullopt;
        }
        out.insert(out.end(), chunk.data(), chunk.data() + produced);
    } while (status != Z_STREAM_END);

    inflateEnd(&stream);
    return out;
}

}  // namespace

std::optional<zip_reader> zip_reader::parse(std::vector<std::uint8_t> archive_bytes) {
    if (archive_bytes.size() < 22U) {
        return std::nullopt;
    }

    const std::size_t max_search = std::min<std::size_t>(archive_bytes.size(), 65557U);
    const std::size_t min_pos = archive_bytes.size() - max_search;
    std::optional<std::size_t> eocd_pos;
    for (std::size_t pos = archive_bytes.size() - 22U;; --pos) {
        if (read_u32_le(&archive_bytes[pos]) == sig_end_of_central_dir) {
            eocd_pos = pos;
            break;
        }
        if (pos == min_pos) break;
    }
    if (!eocd_pos.has_value()) {
        return std::nullopt;
    }

    const std::uint8_t* eocd = &archive_bytes[*eocd_pos];
    const std::uint16_t entry_count = read_u16_le(eocd + 10);
    const std::uint32_t cd_size = read_u32_le(eocd + 12);
    const std::uint32_t cd_offset = read_u32_le(eocd + 16);

    if (static_cast<std::size_t>(cd_offset) > archive_bytes.size() ||
        static_cast<std::size_t>(cd_size) > archive_bytes.size() - static_cast<std::size_t>(cd_offset)) {
        return std::nullopt;
    }

    zip_reader reader(std::move(archive_bytes));
    std::size_t cursor = static_cast<std::size_t>(cd_offset);
    const std::size_t cd_end = cursor + static_cast<std::size_t>(cd_size);

    for (std::uint16_t i = 0; i < entry_count; ++i) {
        if (cursor + 46U > cd_end) {
            return std::nullopt;
        }
        const std::uint8_t* hdr = &reader.bytes_[cursor];
        if (read_u32_le(hdr) != sig_central_dir_header) {
            return std::nullopt;
        }

        zip_entry e;
        e.compression_method = read_u16_le(hdr + 10);
        e.crc32 = read_u32_le(hdr + 16);
        e.compressed_size = read_u32_le(hdr + 20);
        e.uncompressed_size = read_u32_le(hdr + 24);
        const std::uint16_t name_len = read_u16_le(hdr + 28);
        const std::uint16_t extra_len = read_u16_le(hdr + 30);
        const std::uint16_t comment_len = read_u16_le(hdr + 32);
        e.local_header_offset = read_u32_le(hdr + 42);

        const std::size_t next_cursor = cursor + 46U + name_len + extra_len + comment_len;
        if (next_cursor > cd_end) {
            return std::nullopt;
        }
        e.name.assign(reinterpret_cast<const char*>(hdr + 46U), name_len);
        reader.entries_.insert_or_assign(e.name, std::move(e));
        cursor = next_cursor;
    }

    return reader;
}

std::optional<zip_reader> zip_reader::open_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        return std::nullopt;
    }
    std::vector<std::uint8_t> bytes(
        (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return parse(std::move(bytes));
}

bool zip_reader::has_entry(const std::string& name) const noexcept {
    return entries_.find(name) != entries_.end();
}

std::vector<std::string> zip_reader::list_entries() const {
    std::vector<std::string> names;
    names.reserve(entries_.size());
    for (const auto& [name, _] : entries_) {
        names.push_back(name);
    }
    return names;
}

std::optional<std::vector<std::uint8_t>> zip_reader::read_entry(const std::string& name) const {
    const auto it = entries_.find(name);
    if (it == entries_.end()) {
        return std::nullopt;
    }
    const auto& e = it->second;
    const std::size_t lfh_off = static_cast<std::size_t>(e.local_header_offset);
    if (lfh_off + 30U > bytes_.size()) {
        return std::nullopt;
    }
    const std::uint8_t* lfh = &bytes_[lfh_off];
    if (read_u32_le(lfh) != sig_local_file_header) {
        return std::nullopt;
    }
    const std::uint16_t name_len = read_u16_le(lfh + 26);
    const std::uint16_t extra_len = read_u16_le(lfh + 28);
    const std::size_t data_off = lfh_off + 30U + name_len + extra_len;
    if (data_off > bytes_.size() ||
        static_cast<std::size_t>(e.compressed_size) > bytes_.size() - data_off) {
        return std::nullopt;
    }

    const std::uint8_t* payload = &bytes_[data_off];
    std::vector<std::uint8_t> result;
    if (e.compression_method == 0U) {
        result.assign(payload, payload + e.compressed_size);
    } else if (e.compression_method == 8U) {
        const std::size_t max_out = std::max<std::size_t>(e.uncompressed_size, 64U * 1024U * 1024U);
        auto inflated = inflate_raw_deflate(payload, e.compressed_size, max_out);
        if (!inflated.has_value()) {
            return std::nullopt;
        }
        result = std::move(*inflated);
    } else {
        return std::nullopt;
    }

    const uLong actual_crc = ::crc32(::crc32(0L, Z_NULL, 0),
                                     result.data(),
                                     static_cast<uInt>(result.size()));
    if (static_cast<std::uint32_t>(actual_crc) != e.crc32) {
        return std::nullopt;
    }
    return result;
}

std::optional<std::string> zip_reader::read_text(const std::string& name) const {
    const auto data = read_entry(name);
    if (!data.has_value()) {
        return std::nullopt;
    }
    return std::string(reinterpret_cast<const char*>(data->data()), data->size());
}

}  // namespace mc125::assets
