#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mc125::core {

class binary_reader {
public:
    explicit binary_reader(const std::vector<std::uint8_t>& buffer) noexcept
        : data_(buffer.data()), size_(buffer.size()) {}

    binary_reader(const std::uint8_t* data, std::size_t size) noexcept
        : data_(data), size_(size) {}

    [[nodiscard]] std::size_t position() const noexcept { return pos_; }
    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    [[nodiscard]] std::size_t remaining() const noexcept { return size_ - pos_; }
    [[nodiscard]] bool at_end() const noexcept { return pos_ >= size_; }

    [[nodiscard]] std::optional<std::uint8_t> read_u8() noexcept;
    [[nodiscard]] std::optional<std::int8_t> read_i8() noexcept;
    [[nodiscard]] std::optional<bool> read_bool() noexcept;
    [[nodiscard]] std::optional<std::uint16_t> read_u16_be() noexcept;
    [[nodiscard]] std::optional<std::int16_t> read_i16_be() noexcept;
    [[nodiscard]] std::optional<std::int32_t> read_i32_be() noexcept;
    [[nodiscard]] std::optional<std::int64_t> read_i64_be() noexcept;
    [[nodiscard]] std::optional<float> read_f32_be() noexcept;
    [[nodiscard]] std::optional<double> read_f64_be() noexcept;

    [[nodiscard]] std::optional<std::vector<std::uint8_t>> read_bytes(std::size_t count);
    [[nodiscard]] bool skip(std::size_t count) noexcept;

    // NBT string: unsigned 16-bit BE byte length + Java Modified UTF-8 bytes
    [[nodiscard]] std::optional<std::string> read_modified_utf8();

    // Protocol 29 string: signed 16-bit BE UTF-16 code unit count + UTF-16BE bytes
    [[nodiscard]] std::optional<std::string> read_java_utf16be(std::size_t max_chars = 32767);

private:
    [[nodiscard]] bool has_bytes(std::size_t count) const noexcept {
        return count <= remaining();
    }

    const std::uint8_t* data_{nullptr};
    std::size_t size_{0};
    std::size_t pos_{0};
};

class binary_writer {
public:
    binary_writer() = default;
    explicit binary_writer(std::size_t reserve_bytes);

    void write_u8(std::uint8_t value);
    void write_i8(std::int8_t value);
    void write_bool(bool value);
    void write_u16_be(std::uint16_t value);
    void write_i16_be(std::int16_t value);
    void write_i32_be(std::int32_t value);
    void write_i64_be(std::int64_t value);
    void write_f32_be(float value);
    void write_f64_be(double value);
    void write_bytes(const std::uint8_t* data, std::size_t count);
    void write_bytes(const std::vector<std::uint8_t>& bytes);

    // NBT string: unsigned 16-bit BE byte length + Java Modified UTF-8 bytes
    [[nodiscard]] bool write_modified_utf8(std::string_view utf8);

    // Protocol 29 string: signed 16-bit BE UTF-16 code unit count + UTF-16BE bytes
    [[nodiscard]] bool write_java_utf16be(std::string_view utf8, std::size_t max_chars = 32767);

    [[nodiscard]] const std::vector<std::uint8_t>& data() const noexcept { return buffer_; }
    [[nodiscard]] std::vector<std::uint8_t> take_data() noexcept { return std::move(buffer_); }
    [[nodiscard]] std::size_t size() const noexcept { return buffer_.size(); }
    void clear() noexcept { buffer_.clear(); }

private:
    std::vector<std::uint8_t> buffer_;
};

}  // namespace mc125::core
