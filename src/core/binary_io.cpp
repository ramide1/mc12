#include "mc125/core/binary_io.h"

#include <cstring>
#include <limits>

namespace mc125::core {

namespace {

std::optional<std::uint32_t> decode_next_utf8_codepoint(std::string_view input, std::size_t& idx) noexcept {
    if (idx >= input.size()) {
        return std::nullopt;
    }
    const auto b0 = static_cast<std::uint8_t>(input[idx]);
    if (b0 < 0x80U) {
        ++idx;
        return static_cast<std::uint32_t>(b0);
    }
    if ((b0 & 0xE0U) == 0xC0U) {
        if (idx + 1 >= input.size()) return std::nullopt;
        const auto b1 = static_cast<std::uint8_t>(input[idx + 1]);
        if ((b1 & 0xC0U) != 0x80U) return std::nullopt;
        const std::uint32_t cp = ((static_cast<std::uint32_t>(b0 & 0x1FU)) << 6U) |
                                 static_cast<std::uint32_t>(b1 & 0x3FU);
        if (cp < 0x80U) return std::nullopt;
        idx += 2;
        return cp;
    }
    if ((b0 & 0xF0U) == 0xE0U) {
        if (idx + 2 >= input.size()) return std::nullopt;
        const auto b1 = static_cast<std::uint8_t>(input[idx + 1]);
        const auto b2 = static_cast<std::uint8_t>(input[idx + 2]);
        if ((b1 & 0xC0U) != 0x80U || (b2 & 0xC0U) != 0x80U) return std::nullopt;
        const std::uint32_t cp = ((static_cast<std::uint32_t>(b0 & 0x0FU)) << 12U) |
                                 ((static_cast<std::uint32_t>(b1 & 0x3FU)) << 6U) |
                                 static_cast<std::uint32_t>(b2 & 0x3FU);
        if (cp < 0x800U || (cp >= 0xD800U && cp <= 0xDFFFU)) return std::nullopt;
        idx += 3;
        return cp;
    }
    if ((b0 & 0xF8U) == 0xF0U) {
        if (idx + 3 >= input.size()) return std::nullopt;
        const auto b1 = static_cast<std::uint8_t>(input[idx + 1]);
        const auto b2 = static_cast<std::uint8_t>(input[idx + 2]);
        const auto b3 = static_cast<std::uint8_t>(input[idx + 3]);
        if ((b1 & 0xC0U) != 0x80U || (b2 & 0xC0U) != 0x80U || (b3 & 0xC0U) != 0x80U) {
            return std::nullopt;
        }
        const std::uint32_t cp = ((static_cast<std::uint32_t>(b0 & 0x07U)) << 18U) |
                                 ((static_cast<std::uint32_t>(b1 & 0x3FU)) << 12U) |
                                 ((static_cast<std::uint32_t>(b2 & 0x3FU)) << 6U) |
                                 static_cast<std::uint32_t>(b3 & 0x3FU);
        if (cp < 0x10000U || cp > 0x10FFFFU) return std::nullopt;
        idx += 4;
        return cp;
    }
    return std::nullopt;
}

void append_utf8_codepoint(std::string& out, std::uint32_t cp) {
    if (cp <= 0x7FU) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FFU) {
        out.push_back(static_cast<char>(0xC0U | (cp >> 6U)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    } else if (cp <= 0xFFFFU) {
        out.push_back(static_cast<char>(0xE0U | (cp >> 12U)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 6U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    } else {
        out.push_back(static_cast<char>(0xF0U | (cp >> 18U)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 12U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 6U) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    }
}

}  // namespace

std::optional<std::uint8_t> binary_reader::read_u8() noexcept {
    if (!has_bytes(1)) return std::nullopt;
    return data_[pos_++];
}

std::optional<std::int8_t> binary_reader::read_i8() noexcept {
    const auto val = read_u8();
    if (!val.has_value()) return std::nullopt;
    return static_cast<std::int8_t>(*val);
}

std::optional<bool> binary_reader::read_bool() noexcept {
    const auto val = read_u8();
    if (!val.has_value()) return std::nullopt;
    return *val != 0;
}

std::optional<std::uint16_t> binary_reader::read_u16_be() noexcept {
    if (!has_bytes(2)) return std::nullopt;
    const auto b0 = static_cast<std::uint16_t>(data_[pos_]);
    const auto b1 = static_cast<std::uint16_t>(data_[pos_ + 1]);
    pos_ += 2;
    return static_cast<std::uint16_t>((b0 << 8U) | b1);
}

std::optional<std::int16_t> binary_reader::read_i16_be() noexcept {
    const auto val = read_u16_be();
    if (!val.has_value()) return std::nullopt;
    return static_cast<std::int16_t>(*val);
}

std::optional<std::int32_t> binary_reader::read_i32_be() noexcept {
    if (!has_bytes(4)) return std::nullopt;
    const std::uint32_t raw =
        (static_cast<std::uint32_t>(data_[pos_]) << 24U) |
        (static_cast<std::uint32_t>(data_[pos_ + 1]) << 16U) |
        (static_cast<std::uint32_t>(data_[pos_ + 2]) << 8U) |
        static_cast<std::uint32_t>(data_[pos_ + 3]);
    pos_ += 4;
    return static_cast<std::int32_t>(raw);
}

std::optional<std::int64_t> binary_reader::read_i64_be() noexcept {
    if (!has_bytes(8)) return std::nullopt;
    std::uint64_t raw = 0;
    for (std::size_t i = 0; i < 8; ++i) {
        raw = (raw << 8U) | static_cast<std::uint64_t>(data_[pos_ + i]);
    }
    pos_ += 8;
    return static_cast<std::int64_t>(raw);
}

std::optional<float> binary_reader::read_f32_be() noexcept {
    const auto raw = read_i32_be();
    if (!raw.has_value()) return std::nullopt;
    float out{0.0F};
    std::memcpy(&out, &(*raw), sizeof(out));
    return out;
}

std::optional<double> binary_reader::read_f64_be() noexcept {
    const auto raw = read_i64_be();
    if (!raw.has_value()) return std::nullopt;
    double out{0.0};
    std::memcpy(&out, &(*raw), sizeof(out));
    return out;
}

std::optional<std::vector<std::uint8_t>> binary_reader::read_bytes(std::size_t count) {
    if (!has_bytes(count)) return std::nullopt;
    std::vector<std::uint8_t> out(data_ + pos_, data_ + pos_ + count);
    pos_ += count;
    return out;
}

bool binary_reader::skip(std::size_t count) noexcept {
    if (!has_bytes(count)) return false;
    pos_ += count;
    return true;
}

std::optional<std::string> binary_reader::read_modified_utf8() {
    const auto len = read_u16_be();
    if (!len.has_value() || !has_bytes(*len)) return std::nullopt;

    const std::uint8_t* start = data_ + pos_;
    const std::size_t end = *len;
    std::string out;
    out.reserve(end);

    std::size_t i = 0;
    while (i < end) {
        const std::uint8_t b0 = start[i];
        if (b0 < 0x80U) {
            out.push_back(static_cast<char>(b0));
            ++i;
        } else if (b0 == 0xC0U && i + 1 < end && start[i + 1] == 0x80U) {
            // Java Modified UTF-8 encodes U+0000 as 0xC0 0x80
            out.push_back('\0');
            i += 2;
        } else if ((b0 & 0xE0U) == 0xC0U) {
            if (i + 1 >= end) return std::nullopt;
            out.push_back(static_cast<char>(b0));
            out.push_back(static_cast<char>(start[i + 1]));
            i += 2;
        } else if ((b0 & 0xF0U) == 0xE0U) {
            if (i + 2 >= end) return std::nullopt;
            out.push_back(static_cast<char>(b0));
            out.push_back(static_cast<char>(start[i + 1]));
            out.push_back(static_cast<char>(start[i + 2]));
            i += 3;
        } else {
            out.push_back(static_cast<char>(b0));
            ++i;
        }
    }

    pos_ += end;
    return out;
}

std::optional<std::string> binary_reader::read_java_utf16be(std::size_t max_chars) {
    const auto raw_len = read_i16_be();
    if (!raw_len.has_value() || *raw_len < 0) return std::nullopt;

    const auto char_count = static_cast<std::size_t>(*raw_len);
    if (char_count > max_chars) return std::nullopt;
    const std::size_t byte_count = char_count * 2U;
    if (!has_bytes(byte_count)) return std::nullopt;

    std::string out;
    out.reserve(char_count);

    for (std::size_t i = 0; i < char_count; ++i) {
        const auto unit = static_cast<std::uint16_t>(
            (static_cast<std::uint16_t>(data_[pos_]) << 8U) |
            static_cast<std::uint16_t>(data_[pos_ + 1]));
        pos_ += 2;

        if (unit >= 0xD800U && unit <= 0xDBFFU) {
            if (i + 1 >= char_count) return std::nullopt;
            const auto low = static_cast<std::uint16_t>(
                (static_cast<std::uint16_t>(data_[pos_]) << 8U) |
                static_cast<std::uint16_t>(data_[pos_ + 1]));
            if (low < 0xDC00U || low > 0xDFFFU) return std::nullopt;
            pos_ += 2;
            ++i;
            const std::uint32_t cp =
                0x10000U +
                ((static_cast<std::uint32_t>(unit - 0xD800U)) << 10U) +
                static_cast<std::uint32_t>(low - 0xDC00U);
            append_utf8_codepoint(out, cp);
        } else if (unit >= 0xDC00U && unit <= 0xDFFFU) {
            return std::nullopt;
        } else {
            append_utf8_codepoint(out, static_cast<std::uint32_t>(unit));
        }
    }

    return out;
}

binary_writer::binary_writer(std::size_t reserve_bytes) {
    buffer_.reserve(reserve_bytes);
}

void binary_writer::write_u8(std::uint8_t value) {
    buffer_.push_back(value);
}

void binary_writer::write_i8(std::int8_t value) {
    buffer_.push_back(static_cast<std::uint8_t>(value));
}

void binary_writer::write_bool(bool value) {
    buffer_.push_back(value ? 1U : 0U);
}

void binary_writer::write_u16_be(std::uint16_t value) {
    buffer_.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    buffer_.push_back(static_cast<std::uint8_t>(value & 0xFFU));
}

void binary_writer::write_i16_be(std::int16_t value) {
    write_u16_be(static_cast<std::uint16_t>(value));
}

void binary_writer::write_i32_be(std::int32_t value) {
    const auto raw = static_cast<std::uint32_t>(value);
    buffer_.push_back(static_cast<std::uint8_t>((raw >> 24U) & 0xFFU));
    buffer_.push_back(static_cast<std::uint8_t>((raw >> 16U) & 0xFFU));
    buffer_.push_back(static_cast<std::uint8_t>((raw >> 8U) & 0xFFU));
    buffer_.push_back(static_cast<std::uint8_t>(raw & 0xFFU));
}

void binary_writer::write_i64_be(std::int64_t value) {
    const auto raw = static_cast<std::uint64_t>(value);
    for (int shift = 56; shift >= 0; shift -= 8) {
        buffer_.push_back(static_cast<std::uint8_t>((raw >> static_cast<unsigned>(shift)) & 0xFFU));
    }
}

void binary_writer::write_f32_be(float value) {
    std::int32_t raw{0};
    std::memcpy(&raw, &value, sizeof(raw));
    write_i32_be(raw);
}

void binary_writer::write_f64_be(double value) {
    std::int64_t raw{0};
    std::memcpy(&raw, &value, sizeof(raw));
    write_i64_be(raw);
}

void binary_writer::write_bytes(const std::uint8_t* data, std::size_t count) {
    if (count > 0) {
        buffer_.insert(buffer_.end(), data, data + count);
    }
}

void binary_writer::write_bytes(const std::vector<std::uint8_t>& bytes) {
    write_bytes(bytes.data(), bytes.size());
}

bool binary_writer::write_modified_utf8(std::string_view utf8) {
    std::vector<std::uint8_t> encoded;
    encoded.reserve(utf8.size());
    for (char ch : utf8) {
        const auto byte = static_cast<std::uint8_t>(ch);
        if (byte == 0x00U) {
            encoded.push_back(0xC0U);
            encoded.push_back(0x80U);
        } else {
            encoded.push_back(byte);
        }
    }
    if (encoded.size() > std::numeric_limits<std::uint16_t>::max()) {
        return false;
    }
    write_u16_be(static_cast<std::uint16_t>(encoded.size()));
    write_bytes(encoded);
    return true;
}

bool binary_writer::write_java_utf16be(std::string_view utf8, std::size_t max_chars) {
    std::vector<std::uint16_t> units;
    units.reserve(utf8.size());

    std::size_t idx = 0;
    while (idx < utf8.size()) {
        const auto cp = decode_next_utf8_codepoint(utf8, idx);
        if (!cp.has_value()) return false;
        if (*cp <= 0xFFFFU) {
            units.push_back(static_cast<std::uint16_t>(*cp));
        } else {
            const std::uint32_t v = *cp - 0x10000U;
            units.push_back(static_cast<std::uint16_t>(0xD800U + (v >> 10U)));
            units.push_back(static_cast<std::uint16_t>(0xDC00U + (v & 0x3FFU)));
        }
        if (units.size() > max_chars || units.size() > static_cast<std::size_t>(std::numeric_limits<std::int16_t>::max())) {
            return false;
        }
    }

    write_i16_be(static_cast<std::int16_t>(units.size()));
    for (const std::uint16_t u : units) {
        write_u16_be(u);
    }
    return true;
}

}  // namespace mc125::core
