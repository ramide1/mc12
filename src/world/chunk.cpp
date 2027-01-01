#include "mc125/world/chunk.h"

#include "mc125/registries/blocks.h"

#include <deque>

#include <algorithm>

namespace mc125::world {

namespace {

int floor_div_16(std::int32_t v) noexcept {
    return (v >= 0) ? (v >> 4) : ((v - 15) / 16);
}

int mod_16(std::int32_t v) noexcept {
    const int r = v % 16;
    return (r < 0) ? (r + 16) : r;
}

struct light_node {
    std::int32_t x;
    std::int32_t y;
    std::int32_t z;
    std::uint8_t val;
};

constexpr std::array<std::array<std::int32_t, 3>, 6> cardinal_dirs{{
    {-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}
}};

}  // namespace

std::uint8_t chunk_section::read_nibble(
    const std::array<std::uint8_t, section_nibble_bytes>& arr, std::size_t idx) noexcept {
    const std::uint8_t byte = arr[idx >> 1U];
    return ((idx & 1U) == 0U) ? static_cast<std::uint8_t>(byte & 0x0FU)
                              : static_cast<std::uint8_t>((byte >> 4U) & 0x0FU);
}

void chunk_section::write_nibble(
    std::array<std::uint8_t, section_nibble_bytes>& arr, std::size_t idx,
    std::uint8_t value) noexcept {
    const std::uint8_t nibble = static_cast<std::uint8_t>(value & 0x0FU);
    std::uint8_t& byte = arr[idx >> 1U];
    if ((idx & 1U) == 0U) {
        byte = static_cast<std::uint8_t>((byte & 0xF0U) | nibble);
    } else {
        byte = static_cast<std::uint8_t>((byte & 0x0FU) | static_cast<std::uint8_t>(nibble << 4U));
    }
}


bool chunk_section::is_empty() const noexcept {
    if (has_add) {
        for (const std::uint8_t v : add) {
            if (v != 0U) return false;
        }
    }
    for (const std::uint8_t v : blocks) {
        if (v != 0U) return false;
    }
    return true;
}

std::uint16_t chunk_section::get_block_id(int x, int y, int z) const noexcept {
    const std::size_t idx = block_index(x, y, z);
    std::uint16_t id = blocks[idx];
    if (has_add) {
        id = static_cast<std::uint16_t>(id | (static_cast<std::uint16_t>(read_nibble(add, idx)) << 8U));
    }
    return id;
}

void chunk_section::set_block_id(int x, int y, int z, std::uint16_t block_id) noexcept {
    const std::size_t idx = block_index(x, y, z);
    blocks[idx] = static_cast<std::uint8_t>(block_id & 0xFFU);
    const auto upper = static_cast<std::uint8_t>((block_id >> 8U) & 0x0FU);
    if (upper != 0U || has_add) {
        has_add = true;
        write_nibble(add, idx, upper);
    }
}

std::uint8_t chunk_section::get_metadata(int x, int y, int z) const noexcept {
    return read_nibble(metadata, block_index(x, y, z));
}

void chunk_section::set_metadata(int x, int y, int z, std::uint8_t meta) noexcept {
    write_nibble(metadata, block_index(x, y, z), meta);
}

std::uint8_t chunk_section::get_block_light(int x, int y, int z) const noexcept {
    return read_nibble(block_light, block_index(x, y, z));
}

void chunk_section::set_block_light(int x, int y, int z, std::uint8_t value) noexcept {
    write_nibble(block_light, block_index(x, y, z), value);
}

std::uint8_t chunk_section::get_sky_light(int x, int y, int z) const noexcept {
    return read_nibble(sky_light, block_index(x, y, z));
}

void chunk_section::set_sky_light(int x, int y, int z, std::uint8_t value) noexcept {
    write_nibble(sky_light, block_index(x, y, z), value);
}

bool chunk_column::apply_map_chunk(const protocol::pkt_map_chunk& pkt,
                                   const std::vector<std::uint8_t>& inflated_bytes) {
    x = pkt.x;
    z = pkt.z;

    std::size_t primary_count = 0;
    std::size_t add_count = 0;
    for (std::size_t s = 0; s < chunk_section_count; ++s) {
        const auto bit = static_cast<std::uint16_t>(1U << s);
        if ((pkt.primary_bitmap & bit) != 0U) ++primary_count;
        if ((pkt.add_bitmap & bit) != 0U) ++add_count;
    }

    const std::size_t expected_size =
        primary_count * (section_block_count + 3U * section_nibble_bytes) +
        add_count * section_nibble_bytes +
        (pkt.ground_up_continuous ? chunk_biome_bytes : 0U);
    if (inflated_bytes.size() < expected_size) {
        return false;
    }

    std::size_t cursor = 0;
    auto ensure_section = [&](std::size_t s) -> chunk_section& {
        if (!sections[s].has_value()) {
            sections[s].emplace();
        }
        return *sections[s];
    };

    for (std::size_t s = 0; s < chunk_section_count; ++s) {
        if ((pkt.primary_bitmap & static_cast<std::uint16_t>(1U << s)) == 0U) continue;
        auto& sec = ensure_section(s);
        std::copy_n(inflated_bytes.data() + cursor, section_block_count, sec.blocks.data());
        cursor += section_block_count;
    }
    for (std::size_t s = 0; s < chunk_section_count; ++s) {
        if ((pkt.primary_bitmap & static_cast<std::uint16_t>(1U << s)) == 0U) continue;
        auto& sec = ensure_section(s);
        std::copy_n(inflated_bytes.data() + cursor, section_nibble_bytes, sec.metadata.data());
        cursor += section_nibble_bytes;
    }
    for (std::size_t s = 0; s < chunk_section_count; ++s) {
        if ((pkt.primary_bitmap & static_cast<std::uint16_t>(1U << s)) == 0U) continue;
        auto& sec = ensure_section(s);
        std::copy_n(inflated_bytes.data() + cursor, section_nibble_bytes, sec.block_light.data());
        cursor += section_nibble_bytes;
    }
    for (std::size_t s = 0; s < chunk_section_count; ++s) {
        if ((pkt.primary_bitmap & static_cast<std::uint16_t>(1U << s)) == 0U) continue;
        auto& sec = ensure_section(s);
        std::copy_n(inflated_bytes.data() + cursor, section_nibble_bytes, sec.sky_light.data());
        cursor += section_nibble_bytes;
    }
    for (std::size_t s = 0; s < chunk_section_count; ++s) {
        if ((pkt.add_bitmap & static_cast<std::uint16_t>(1U << s)) == 0U) continue;
        auto& sec = ensure_section(s);
        sec.has_add = true;
        std::copy_n(inflated_bytes.data() + cursor, section_nibble_bytes, sec.add.data());
        cursor += section_nibble_bytes;
    }
    if (pkt.ground_up_continuous) {
        std::copy_n(inflated_bytes.data() + cursor, chunk_biome_bytes, biomes.data());
    }
    return true;
}

std::uint16_t chunk_column::get_block_id(int local_x, int y, int local_z) const noexcept {
    if (y < 0 || y >= 256 || local_x < 0 || local_x >= 16 || local_z < 0 || local_z >= 16) {
        return 0U;
    }
    const auto& sec = sections[static_cast<std::size_t>(y >> 4)];
    if (!sec.has_value()) return 0U;
    return sec->get_block_id(local_x, y & 0x0F, local_z);
}

std::uint8_t chunk_column::get_metadata(int local_x, int y, int local_z) const noexcept {
    if (y < 0 || y >= 256 || local_x < 0 || local_x >= 16 || local_z < 0 || local_z >= 16) {
        return 0U;
    }
    const auto& sec = sections[static_cast<std::size_t>(y >> 4)];
    if (!sec.has_value()) return 0U;
    return sec->get_metadata(local_x, y & 0x0F, local_z);
}

std::uint8_t chunk_column::get_block_light(int local_x, int y, int local_z) const noexcept {
    if (y < 0 || y >= 256 || local_x < 0 || local_x >= 16 || local_z < 0 || local_z >= 16) {
        return 0U;
    }
    const auto& sec = sections[static_cast<std::size_t>(y >> 4)];
    if (!sec.has_value()) return 0U;
    return sec->get_block_light(local_x, y & 0x0F, local_z);
}

std::uint8_t chunk_column::get_sky_light(int local_x, int y, int local_z) const noexcept {
    if (y >= 256) return 15U;
    if (y < 0 || local_x < 0 || local_x >= 16 || local_z < 0 || local_z >= 16) {
        return 0U;
    }
    const auto& sec = sections[static_cast<std::size_t>(y >> 4)];
    if (!sec.has_value()) return 15U;
    return sec->get_sky_light(local_x, y & 0x0F, local_z);
}

void chunk_column::set_block_light(int local_x, int y, int local_z, std::uint8_t value) {
    if (y < 0 || y >= 256 || local_x < 0 || local_x >= 16 || local_z < 0 || local_z >= 16) {
        return;
    }
    auto& sec = sections[static_cast<std::size_t>(y >> 4)];
    if (!sec.has_value()) {
        sec.emplace();
    }
    sec->set_block_light(local_x, y & 0x0F, local_z, value);
}

void chunk_column::set_sky_light(int local_x, int y, int local_z, std::uint8_t value) {
    if (y < 0 || y >= 256 || local_x < 0 || local_x >= 16 || local_z < 0 || local_z >= 16) {
        return;
    }
    auto& sec = sections[static_cast<std::size_t>(y >> 4)];
    if (!sec.has_value()) {
        sec.emplace();
    }
    sec->set_sky_light(local_x, y & 0x0F, local_z, value);
}

void chunk_column::set_block(int local_x, int y, int local_z, std::uint16_t block_id,
                             std::uint8_t meta) {
    if (y < 0 || y >= 256 || local_x < 0 || local_x >= 16 || local_z < 0 || local_z >= 16) {
        return;
    }
    auto& sec = sections[static_cast<std::size_t>(y >> 4)];
    if (!sec.has_value()) {
        sec.emplace();
    }
    sec->set_block_id(local_x, y & 0x0F, local_z, block_id);
    sec->set_metadata(local_x, y & 0x0F, local_z, meta);
}

std::uint8_t chunk_column::get_biome(int local_x, int local_z) const noexcept {
    if (local_x < 0 || local_x >= 16 || local_z < 0 || local_z >= 16) return 0U;
    return biomes[static_cast<std::size_t>((local_z << 4) | local_x)];
}

void world_cache::apply_pre_chunk(const protocol::pkt_pre_chunk& pkt) {
    const auto key = std::make_pair(pkt.x, pkt.z);
    if (pkt.mode) {
        auto& col = chunks_[key];
        col.x = pkt.x;
        col.z = pkt.z;
    } else {
        chunks_.erase(key);
    }
}

bool world_cache::apply_map_chunk(const protocol::pkt_map_chunk& pkt,
                                  const std::vector<std::uint8_t>& inflated_bytes) {
    auto& col = chunks_[std::make_pair(pkt.x, pkt.z)];
    return col.apply_map_chunk(pkt, inflated_bytes);
}

void world_cache::apply_multi_block_change(const protocol::pkt_multi_block_change& pkt) {
    const auto it = chunks_.find(std::make_pair(pkt.chunk_x, pkt.chunk_z));
    if (it == chunks_.end()) return;
    for (const auto& rec : pkt.records) {
        it->second.set_block(rec.local_x, rec.y, rec.local_z, rec.block_id, rec.metadata);
    }
}

void world_cache::apply_block_change(const protocol::pkt_block_change& pkt) {
    const auto cx = floor_div_16(pkt.x);
    const auto cz = floor_div_16(pkt.z);
    const auto it = chunks_.find(std::make_pair(cx, cz));
    if (it == chunks_.end()) return;
    it->second.set_block(mod_16(pkt.x), static_cast<std::uint8_t>(pkt.y), mod_16(pkt.z),
                         static_cast<std::uint8_t>(pkt.block_type),
                         static_cast<std::uint8_t>(pkt.metadata));
}

void world_cache::set_block(std::int32_t wx, std::int32_t wy, std::int32_t wz,
                            std::uint16_t block_id, std::uint8_t meta) {
    if (wy < 0 || wy >= 256) return;
    const auto cx = floor_div_16(wx);
    const auto cz = floor_div_16(wz);
    const auto it = chunks_.find(std::make_pair(cx, cz));
    if (it == chunks_.end()) return;
    it->second.set_block(mod_16(wx), static_cast<int>(wy), mod_16(wz), block_id, meta);
}

const chunk_column* world_cache::find_chunk(std::int32_t chunk_x,
                                            std::int32_t chunk_z) const noexcept {
    const auto it = chunks_.find(std::make_pair(chunk_x, chunk_z));
    if (it == chunks_.end()) return nullptr;
    return &it->second;
}

std::uint16_t world_cache::get_block_id(std::int32_t wx, std::int32_t wy,
                                        std::int32_t wz) const noexcept {
    const auto* col = find_chunk(floor_div_16(wx), floor_div_16(wz));
    if (!col) return 0U;
    return col->get_block_id(mod_16(wx), wy, mod_16(wz));
}

std::uint8_t world_cache::get_metadata(std::int32_t wx, std::int32_t wy,
                                       std::int32_t wz) const noexcept {
    const auto* col = find_chunk(floor_div_16(wx), floor_div_16(wz));
    if (!col) return 0U;
    return col->get_metadata(mod_16(wx), wy, mod_16(wz));
}

std::uint8_t world_cache::get_block_light(std::int32_t wx, std::int32_t wy,
                                          std::int32_t wz) const noexcept {
    const auto* col = find_chunk(floor_div_16(wx), floor_div_16(wz));
    if (!col) return 0U;
    return col->get_block_light(mod_16(wx), wy, mod_16(wz));
}

std::uint8_t world_cache::get_sky_light(std::int32_t wx, std::int32_t wy,
                                        std::int32_t wz) const noexcept {
    const auto* col = find_chunk(floor_div_16(wx), floor_div_16(wz));
    if (!col) return 15U;
    return col->get_sky_light(mod_16(wx), wy, mod_16(wz));
}

void world_cache::set_block_light(std::int32_t wx, std::int32_t wy,
                                  std::int32_t wz, std::uint8_t value) {
    const auto it = chunks_.find(std::make_pair(floor_div_16(wx), floor_div_16(wz)));
    if (it == chunks_.end()) return;
    it->second.set_block_light(mod_16(wx), wy, mod_16(wz), value);
}

void world_cache::set_sky_light(std::int32_t wx, std::int32_t wy,
                                std::int32_t wz, std::uint8_t value) {
    const auto it = chunks_.find(std::make_pair(floor_div_16(wx), floor_div_16(wz)));
    if (it == chunks_.end()) return;
    it->second.set_sky_light(mod_16(wx), wy, mod_16(wz), value);
}


void world_cache::relight_block(std::int32_t wx, std::int32_t wy, std::int32_t wz) {
    const std::int32_t base_cx = floor_div_16(wx);
    const std::int32_t base_cz = floor_div_16(wz);
    if (wy < 0 || wy >= 256) {
        return;
    }
    // Cache 3x3 chunk pointers to avoid repeated std::map lookups during BFS relighting.
    std::array<chunk_column*, 9> cached_cols{};
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            auto it = chunks_.find({base_cx + dx, base_cz + dz});
            cached_cols[static_cast<std::size_t>((dz + 1) * 3 + (dx + 1))] =
                (it == chunks_.end()) ? nullptr : &it->second;
        }
    }
    if (cached_cols[4] == nullptr) {
        return;
    }

    auto find_col_mut = [&](std::int32_t x, std::int32_t z) -> chunk_column* {
        const std::int32_t dx = floor_div_16(x) - base_cx;
        const std::int32_t dz = floor_div_16(z) - base_cz;
        if (dx >= -1 && dx <= 1 && dz >= -1 && dz <= 1) {
            return cached_cols[static_cast<std::size_t>((dz + 1) * 3 + (dx + 1))];
        }
        auto it = chunks_.find({base_cx + dx, base_cz + dz});
        return (it == chunks_.end()) ? nullptr : &it->second;
    };

    auto get_b = [&](std::int32_t x, std::int32_t y, std::int32_t z) -> std::uint16_t {
        if (y < 0 || y >= 256) return 0U;
        const auto* col = find_col_mut(x, z);
        return (col == nullptr) ? 0U : col->get_block_id(mod_16(x), y, mod_16(z));
    };

    auto propagate = [&](bool is_sky) {
        auto get_l = [&](std::int32_t x, std::int32_t y, std::int32_t z) -> std::uint8_t {
            if (y < 0 || y >= 256) return is_sky ? 15U : 0U;
            const auto* col = find_col_mut(x, z);
            if (col == nullptr) return is_sky ? 15U : 0U;
            return is_sky ? col->get_sky_light(mod_16(x), y, mod_16(z))
                          : col->get_block_light(mod_16(x), y, mod_16(z));
        };
        auto set_l = [&](std::int32_t x, std::int32_t y, std::int32_t z, std::uint8_t v) {
            if (y < 0 || y >= 256) return;
            auto* col = find_col_mut(x, z);
            if (col == nullptr) return;
            if (is_sky) {
                col->set_sky_light(mod_16(x), y, mod_16(z), v);
            } else {
                col->set_block_light(mod_16(x), y, mod_16(z), v);
            }
        };

        auto is_open_to_sky = [&](std::int32_t x, std::int32_t y, std::int32_t z) -> bool {
            const auto* col = find_col_mut(x, z);
            if (col == nullptr) return true;
            const int lx = mod_16(x);
            const int lz = mod_16(z);
            for (std::int32_t cy = y; cy < 256; ++cy) {
                if (registries::get_block_info(col->get_block_id(lx, cy, lz)).light_opacity > 0U) {
                    return false;
                }
            }
            return true;
        };

        const auto& self_info = registries::get_block_info(get_b(wx, wy, wz));
        const int self_opacity = std::max(1, static_cast<int>(self_info.light_opacity));

        int direct_target = 0;
        if (!is_sky) {
            direct_target = static_cast<int>(self_info.light_emission);
        } else if (is_open_to_sky(wx, wy, wz)) {
            direct_target = 15;
        }

        int target = direct_target;
        const std::uint8_t cur_old = get_l(wx, wy, wz);
        if (!self_info.opaque && direct_target >= static_cast<int>(cur_old)) {
            for (const auto& d : cardinal_dirs) {
                const std::int32_t nx = wx + d[0];
                const std::int32_t ny = wy + d[1];
                const std::int32_t nz = wz + d[2];
                if (ny < 0 || ny >= 256) continue;
                const int n_val = static_cast<int>(get_l(nx, ny, nz));
                const int propagated = (is_sky && d[1] == 1 && n_val == 15 && self_info.light_opacity == 0U)
                                           ? 15
                                           : (n_val - self_opacity);
                if (propagated > target) {
                    target = propagated;
                }
            }
        }
        target = std::clamp(target, 0, 15);

        const std::uint8_t old_val = get_l(wx, wy, wz);
        std::deque<light_node> remove_q;
        std::deque<light_node> add_q;

        if (static_cast<std::uint8_t>(target) < old_val) {
            set_l(wx, wy, wz, 0U);
            remove_q.push_back(light_node{wx, wy, wz, old_val});
            while (!remove_q.empty()) {
                const light_node cur = remove_q.front();
                remove_q.pop_front();
                for (const auto& d : cardinal_dirs) {
                    const std::int32_t nx = cur.x + d[0];
                    const std::int32_t ny = cur.y + d[1];
                    const std::int32_t nz = cur.z + d[2];
                    if (ny < 0 || ny >= 256) continue;
                    if (find_col_mut(nx, nz) == nullptr) continue;
                    const std::uint8_t n_val = get_l(nx, ny, nz);
                    const bool sky_beam_down = is_sky && d[1] == -1 && cur.val == 15U;
                    if (n_val != 0U && (n_val < cur.val || (sky_beam_down && n_val == 15U))) {
                        set_l(nx, ny, nz, 0U);
                        remove_q.push_back(light_node{nx, ny, nz, n_val});
                    } else if (n_val >= cur.val) {
                        add_q.push_back(light_node{nx, ny, nz, n_val});
                    }
                }
            }
        }

        const auto new_target = static_cast<std::uint8_t>(target);
        if (new_target > get_l(wx, wy, wz)) {
            set_l(wx, wy, wz, new_target);
            add_q.push_back(light_node{wx, wy, wz, new_target});
        }

        while (!add_q.empty()) {
            const light_node cur = add_q.front();
            add_q.pop_front();
            const std::uint8_t val = get_l(cur.x, cur.y, cur.z);
            if (val <= 1U) continue;
            for (const auto& d : cardinal_dirs) {
                const std::int32_t nx = cur.x + d[0];
                const std::int32_t ny = cur.y + d[1];
                const std::int32_t nz = cur.z + d[2];
                if (ny < 0 || ny >= 256) continue;
                if (find_col_mut(nx, nz) == nullptr) continue;
                const auto& n_info = registries::get_block_info(get_block_id(nx, ny, nz));
                if (n_info.opaque) continue;
                const int step = std::max(1, static_cast<int>(n_info.light_opacity));
                const int next_val = (is_sky && d[1] == -1 && val == 15U && n_info.light_opacity == 0U)
                                         ? 15
                                         : (static_cast<int>(val) - step);
                if (next_val > static_cast<int>(get_l(nx, ny, nz))) {
                    const auto nv = static_cast<std::uint8_t>(next_val);
                    set_l(nx, ny, nz, nv);
                    add_q.push_back(light_node{nx, ny, nz, nv});
                }
            }
        }
    };

    propagate(false);
    propagate(true);
}

}  // namespace mc125::world
