#include "mc125/nbt/compression.h"

#include <zlib.h>

#include <array>
#include <limits>

namespace mc125::nbt {

namespace {

int window_bits_for(compression_format format) noexcept {
    return (format == compression_format::gzip) ? (15 + 16) : 15;
}

}  // namespace

std::optional<std::vector<std::uint8_t>> compress_bytes(
    const std::vector<std::uint8_t>& input,
    compression_format format) {
    if (input.size() > std::numeric_limits<uInt>::max()) {
        return std::nullopt;
    }

    z_stream stream{};
    if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, window_bits_for(format), 8,
                     Z_DEFAULT_STRATEGY) != Z_OK) {
        return std::nullopt;
    }

    stream.next_in = const_cast<Bytef*>(reinterpret_cast<const Bytef*>(input.data()));
    stream.avail_in = static_cast<uInt>(input.size());

    std::vector<std::uint8_t> output;
    std::array<std::uint8_t, 16384> chunk{};

    int status = Z_OK;
    do {
        stream.next_out = chunk.data();
        stream.avail_out = static_cast<uInt>(chunk.size());
        status = deflate(&stream, Z_FINISH);
        if (status != Z_OK && status != Z_STREAM_END) {
            deflateEnd(&stream);
            return std::nullopt;
        }
        const std::size_t produced = chunk.size() - stream.avail_out;
        output.insert(output.end(), chunk.data(), chunk.data() + produced);
    } while (status != Z_STREAM_END);

    deflateEnd(&stream);
    return output;
}

std::optional<std::vector<std::uint8_t>> decompress_bytes(
    const std::uint8_t* data,
    std::size_t size,
    compression_format format,
    std::size_t max_output_bytes) {
    if (size > std::numeric_limits<uInt>::max()) {
        return std::nullopt;
    }

    z_stream stream{};
    if (inflateInit2(&stream, window_bits_for(format)) != Z_OK) {
        return std::nullopt;
    }

    stream.next_in = const_cast<Bytef*>(reinterpret_cast<const Bytef*>(data));
    stream.avail_in = static_cast<uInt>(size);

    std::vector<std::uint8_t> output;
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
        if (output.size() + produced > max_output_bytes) {
            inflateEnd(&stream);
            return std::nullopt;
        }
        output.insert(output.end(), chunk.data(), chunk.data() + produced);
    } while (status != Z_STREAM_END);

    inflateEnd(&stream);
    return output;
}

std::optional<std::vector<std::uint8_t>> decompress_bytes(
    const std::vector<std::uint8_t>& input,
    compression_format format,
    std::size_t max_output_bytes) {
    return decompress_bytes(input.data(), input.size(), format, max_output_bytes);
}

}  // namespace mc125::nbt
