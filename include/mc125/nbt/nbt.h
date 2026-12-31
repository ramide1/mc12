#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace mc125::nbt {

enum class tag_type : std::uint8_t {
    end = 0,
    byte = 1,
    short_val = 2,
    int_val = 3,
    long_val = 4,
    float_val = 5,
    double_val = 6,
    byte_array = 7,
    string_val = 8,
    list = 9,
    compound = 10,
    int_array = 11
};

struct tag;

struct list_tag {
    tag_type element_type{tag_type::end};
    std::vector<tag> elements;
};

using compound_tag = std::map<std::string, tag>;

struct tag {
    using payload_t = std::variant<
        std::monostate,
        std::int8_t,
        std::int16_t,
        std::int32_t,
        std::int64_t,
        float,
        double,
        std::vector<std::int8_t>,
        std::string,
        list_tag,
        compound_tag,
        std::vector<std::int32_t>>;

    payload_t value;

    [[nodiscard]] tag_type type() const noexcept {
        return static_cast<tag_type>(value.index());
    }
};

struct named_tag {
    std::string name;
    tag root;
};

[[nodiscard]] std::optional<named_tag> decode_nbt(
    const std::vector<std::uint8_t>& bytes,
    std::size_t max_depth = 512);

[[nodiscard]] std::optional<std::vector<std::uint8_t>> encode_nbt(
    const named_tag& root,
    std::size_t max_depth = 512);

}  // namespace mc125::nbt
