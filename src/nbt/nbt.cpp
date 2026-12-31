#include "mc125/nbt/nbt.h"

#include "mc125/core/binary_io.h"

#include <limits>

namespace mc125::nbt {

namespace {

using mc125::core::binary_reader;
using mc125::core::binary_writer;

std::optional<tag> read_payload(binary_reader& r, tag_type type, std::size_t depth, std::size_t max_depth) {
    if (depth > max_depth) {
        return std::nullopt;
    }

    switch (type) {
        case tag_type::end:
            return tag{std::monostate{}};
        case tag_type::byte: {
            const auto v = r.read_i8();
            if (!v) return std::nullopt;
            return tag{*v};
        }
        case tag_type::short_val: {
            const auto v = r.read_i16_be();
            if (!v) return std::nullopt;
            return tag{*v};
        }
        case tag_type::int_val: {
            const auto v = r.read_i32_be();
            if (!v) return std::nullopt;
            return tag{*v};
        }
        case tag_type::long_val: {
            const auto v = r.read_i64_be();
            if (!v) return std::nullopt;
            return tag{*v};
        }
        case tag_type::float_val: {
            const auto v = r.read_f32_be();
            if (!v) return std::nullopt;
            return tag{*v};
        }
        case tag_type::double_val: {
            const auto v = r.read_f64_be();
            if (!v) return std::nullopt;
            return tag{*v};
        }
        case tag_type::byte_array: {
            const auto len = r.read_i32_be();
            if (!len || *len < 0) return std::nullopt;
            const auto count = static_cast<std::size_t>(*len);
            if (count > r.remaining()) return std::nullopt;
            std::vector<std::int8_t> arr;
            arr.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                const auto b = r.read_i8();
                if (!b) return std::nullopt;
                arr.push_back(*b);
            }
            return tag{std::move(arr)};
        }
        case tag_type::string_val: {
            const auto s = r.read_modified_utf8();
            if (!s) return std::nullopt;
            return tag{std::move(*s)};
        }
        case tag_type::list: {
            const auto elem_raw = r.read_u8();
            const auto len = r.read_i32_be();
            if (!elem_raw || !len || *elem_raw > 11U || *len < 0) return std::nullopt;
            list_tag list;
            list.element_type = static_cast<tag_type>(*elem_raw);
            const auto count = static_cast<std::size_t>(*len);
            if (count > 0 && list.element_type == tag_type::end) {
                return std::nullopt;
            }
            list.elements.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                auto elem = read_payload(r, list.element_type, depth + 1, max_depth);
                if (!elem) return std::nullopt;
                list.elements.push_back(std::move(*elem));
            }
            return tag{std::move(list)};
        }
        case tag_type::compound: {
            compound_tag compound;
            while (true) {
                const auto entry_raw = r.read_u8();
                if (!entry_raw || *entry_raw > 11U) return std::nullopt;
                const auto entry_type = static_cast<tag_type>(*entry_raw);
                if (entry_type == tag_type::end) {
                    break;
                }
                const auto name = r.read_modified_utf8();
                if (!name) return std::nullopt;
                auto payload = read_payload(r, entry_type, depth + 1, max_depth);
                if (!payload) return std::nullopt;
                compound.insert_or_assign(*name, std::move(*payload));
            }
            return tag{std::move(compound)};
        }
        case tag_type::int_array: {
            const auto len = r.read_i32_be();
            if (!len || *len < 0) return std::nullopt;
            const auto count = static_cast<std::size_t>(*len);
            if (count > r.remaining() / 4U) return std::nullopt;
            std::vector<std::int32_t> arr;
            arr.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                const auto v = r.read_i32_be();
                if (!v) return std::nullopt;
                arr.push_back(*v);
            }
            return tag{std::move(arr)};
        }
    }
    return std::nullopt;
}

bool write_payload(binary_writer& w, const tag& t, std::size_t depth, std::size_t max_depth) {
    if (depth > max_depth) {
        return false;
    }

    switch (t.type()) {
        case tag_type::end:
            return true;
        case tag_type::byte:
            w.write_i8(std::get<std::int8_t>(t.value));
            return true;
        case tag_type::short_val:
            w.write_i16_be(std::get<std::int16_t>(t.value));
            return true;
        case tag_type::int_val:
            w.write_i32_be(std::get<std::int32_t>(t.value));
            return true;
        case tag_type::long_val:
            w.write_i64_be(std::get<std::int64_t>(t.value));
            return true;
        case tag_type::float_val:
            w.write_f32_be(std::get<float>(t.value));
            return true;
        case tag_type::double_val:
            w.write_f64_be(std::get<double>(t.value));
            return true;
        case tag_type::byte_array: {
            const auto& arr = std::get<std::vector<std::int8_t>>(t.value);
            if (arr.size() > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
                return false;
            }
            w.write_i32_be(static_cast<std::int32_t>(arr.size()));
            for (const std::int8_t b : arr) {
                w.write_i8(b);
            }
            return true;
        }
        case tag_type::string_val:
            return w.write_modified_utf8(std::get<std::string>(t.value));
        case tag_type::list: {
            const auto& list = std::get<list_tag>(t.value);
            if (list.elements.size() > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
                return false;
            }
            w.write_u8(static_cast<std::uint8_t>(list.element_type));
            w.write_i32_be(static_cast<std::int32_t>(list.elements.size()));
            for (const auto& elem : list.elements) {
                if (elem.type() != list.element_type) {
                    return false;
                }
                if (!write_payload(w, elem, depth + 1, max_depth)) {
                    return false;
                }
            }
            return true;
        }
        case tag_type::compound: {
            const auto& compound = std::get<compound_tag>(t.value);
            for (const auto& [name, val] : compound) {
                if (val.type() == tag_type::end) {
                    return false;
                }
                w.write_u8(static_cast<std::uint8_t>(val.type()));
                if (!w.write_modified_utf8(name)) {
                    return false;
                }
                if (!write_payload(w, val, depth + 1, max_depth)) {
                    return false;
                }
            }
            w.write_u8(static_cast<std::uint8_t>(tag_type::end));
            return true;
        }
        case tag_type::int_array: {
            const auto& arr = std::get<std::vector<std::int32_t>>(t.value);
            if (arr.size() > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
                return false;
            }
            w.write_i32_be(static_cast<std::int32_t>(arr.size()));
            for (const std::int32_t v : arr) {
                w.write_i32_be(v);
            }
            return true;
        }
    }
    return false;
}

}  // namespace

std::optional<named_tag> decode_nbt(const std::vector<std::uint8_t>& bytes, std::size_t max_depth) {
    binary_reader r(bytes);
    const auto type_raw = r.read_u8();
    if (!type_raw || *type_raw > 11U) {
        return std::nullopt;
    }
    const auto root_type = static_cast<tag_type>(*type_raw);
    if (root_type == tag_type::end) {
        return named_tag{"", tag{std::monostate{}}};
    }
    const auto name = r.read_modified_utf8();
    if (!name) {
        return std::nullopt;
    }
    auto payload = read_payload(r, root_type, 0, max_depth);
    if (!payload) {
        return std::nullopt;
    }
    return named_tag{std::move(*name), std::move(*payload)};
}

std::optional<std::vector<std::uint8_t>> encode_nbt(const named_tag& root, std::size_t max_depth) {
    binary_writer w;
    w.write_u8(static_cast<std::uint8_t>(root.root.type()));
    if (root.root.type() != tag_type::end) {
        if (!w.write_modified_utf8(root.name)) {
            return std::nullopt;
        }
        if (!write_payload(w, root.root, 0, max_depth)) {
            return std::nullopt;
        }
    }
    return w.take_data();
}

}  // namespace mc125::nbt
