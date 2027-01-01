#include "mc125/world/local_world.h"

#include "mc125/nbt/compression.h"
#include "mc125/nbt/nbt.h"
#include "mc125/rng/java_random.h"
#include "mc125/storage/anvil_region.h"
#include "mc125/world/worldgen.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>

namespace mc125::world {

namespace {

int floor_div_32(std::int32_t v) noexcept {
    return (v >= 0) ? (v >> 5) : ((v - 31) / 32);
}

int mod_32(std::int32_t v) noexcept {
    const int r = v % 32;
    return (r < 0) ? (r + 32) : r;
}

std::string region_file_path(const std::string& world_dir, std::int32_t chunk_x,
                             std::int32_t chunk_z) {
    const int rx = floor_div_32(chunk_x);
    const int rz = floor_div_32(chunk_z);
    return (std::filesystem::path(world_dir) / "region" /
            ("r." + std::to_string(rx) + "." + std::to_string(rz) + ".mca")).string();
}

std::optional<std::vector<std::uint8_t>> read_all_bytes(const std::string& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return std::nullopt;
    const auto sz = in.tellg();
    if (sz < 0) return std::nullopt;
    std::vector<std::uint8_t> buf(static_cast<std::size_t>(sz));
    in.seekg(0, std::ios::beg);
    if (!buf.empty() && !in.read(reinterpret_cast<char*>(buf.data()), sz)) {
        return std::nullopt;
    }
    return buf;
}

bool write_all_bytes(const std::string& path, const std::vector<std::uint8_t>& bytes) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    if (!bytes.empty()) {
        out.write(reinterpret_cast<const char*>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
    }
    return out.good();
}

const nbt::tag* find_in_compound(const nbt::compound_tag& comp, const std::string& key) {
    const auto it = comp.find(key);
    return (it == comp.end()) ? nullptr : &it->second;
}

template <std::size_t N>
nbt::tag make_byte_array_tag(const std::array<std::uint8_t, N>& arr) {
    std::vector<std::int8_t> out(N);
    for (std::size_t i = 0; i < N; ++i) {
        out[i] = static_cast<std::int8_t>(arr[i]);
    }
    return nbt::tag{std::move(out)};
}

template <std::size_t N>
bool copy_byte_array_tag(const nbt::compound_tag& comp, const char* key,
                         std::array<std::uint8_t, N>& dst) {
    const auto* v = find_in_compound(comp, key);
    if (!v) return false;
    const auto* bytes = std::get_if<std::vector<std::int8_t>>(&v->value);
    if (!bytes || bytes->size() != N) return false;
    for (std::size_t i = 0; i < N; ++i) {
        dst[i] = static_cast<std::uint8_t>((*bytes)[i]);
    }
    return true;
}

}  // namespace

void local_world::generate_flat_chunk(std::int32_t chunk_x, std::int32_t chunk_z) {
    world_.apply_pre_chunk(protocol::pkt_pre_chunk{chunk_x, chunk_z, true});
    const std::int32_t ox = chunk_x * 16;
    const std::int32_t oz = chunk_z * 16;

    for (int lz = 0; lz < 16; ++lz) {
        for (int lx = 0; lx < 16; ++lx) {
            const std::int32_t wx = ox + lx;
            const std::int32_t wz = oz + lz;
            world_.apply_block_change(protocol::pkt_block_change{wx, 0, wz, 7, 0});  // bedrock
            world_.apply_block_change(protocol::pkt_block_change{wx, 1, wz, 3, 0});  // dirt
            world_.apply_block_change(protocol::pkt_block_change{wx, 2, wz, 3, 0});  // dirt
            world_.apply_block_change(protocol::pkt_block_change{wx, 3, wz, 2, 0});  // grass
            for (int y = 4; y < 16; ++y) {
                world_.set_sky_light(wx, y, wz, 15U);
            }
        }
    }
}


namespace {

double hash_grid(std::int64_t seed, std::int32_t gx, std::int32_t gz) noexcept {
    std::int64_t s = seed;
    s ^= static_cast<std::int64_t>(gx) * 341873128712LL;
    s ^= static_cast<std::int64_t>(gz) * 132897987541LL;
    rng::java_random rng(s);
    return rng.next_double();
}

double smoothstep(double t) noexcept {
    return t * t * (3.0 - 2.0 * t);
}

double value_noise_2d(std::int64_t seed, double x, double z) noexcept {
    const auto x0 = static_cast<std::int32_t>(std::floor(x));
    const auto z0 = static_cast<std::int32_t>(std::floor(z));
    const double tx = smoothstep(x - static_cast<double>(x0));
    const double tz = smoothstep(z - static_cast<double>(z0));

    const double v00 = hash_grid(seed, x0, z0);
    const double v10 = hash_grid(seed, x0 + 1, z0);
    const double v01 = hash_grid(seed, x0, z0 + 1);
    const double v11 = hash_grid(seed, x0 + 1, z0 + 1);

    const double nx0 = v00 + (v10 - v00) * tx;
    const double nx1 = v01 + (v11 - v01) * tx;
    return nx0 + (nx1 - nx0) * tz;
}

}  // namespace

void local_world::generate_terrain_chunk(std::int32_t chunk_x, std::int32_t chunk_z) {
    world_.apply_pre_chunk(protocol::pkt_pre_chunk{chunk_x, chunk_z, true});
    const std::int32_t ox = chunk_x * 16;
    const std::int32_t oz = chunk_z * 16;
    constexpr int sea_level = 62;
    auto* col_mut = const_cast<chunk_column*>(world_.find_chunk(chunk_x, chunk_z));

    for (int lz = 0; lz < 16; ++lz) {
        for (int lx = 0; lx < 16; ++lx) {
            const std::int32_t wx = ox + lx;
            const std::int32_t wz = oz + lz;
            const std::uint8_t biome_id = sample_genlayer_biome(seed_, wx, wz);
            if (col_mut != nullptr) {
                col_mut->biomes[static_cast<std::size_t>(lz * 16 + lx)] = biome_id;
            }
            const auto brule = get_biome_surface_rule(biome_id);
            const bool hilly = (biome_id == 3U || biome_id == 13U || biome_id == 17U ||
                                biome_id == 18U || biome_id == 19U || biome_id == 20U || biome_id == 22U);
            const double base_h = (biome_id == 0U || biome_id == 10U) ? 46.0 : (hilly ? 68.0 : 56.0);
            const double amp1 = hilly ? 22.0 : 14.0;

            const double n1 = value_noise_2d(seed_, static_cast<double>(wx) / 32.0,
                                             static_cast<double>(wz) / 32.0);
            const double n2 = value_noise_2d(static_cast<std::int64_t>(static_cast<std::uint64_t>(seed_) ^ 0x9E3779B97F4A7C15ULL),
                                             static_cast<double>(wx) / 12.0,
                                             static_cast<double>(wz) / 12.0);
            const int height = std::clamp(
                static_cast<int>(base_h + n1 * amp1 + n2 * 5.0), 4, 120);

            world_.apply_block_change(protocol::pkt_block_change{wx, 0, wz, 7, 0});  // bedrock
            for (int y = 1; y < height - 3; ++y) {
                world_.apply_block_change(protocol::pkt_block_change{wx, static_cast<std::int8_t>(y), wz, 1, 0});  // stone
            }
            const std::uint8_t top_block = (height <= sea_level) ? std::uint8_t{12U} : static_cast<std::uint8_t>(brule.top_block);
            const std::uint8_t filler = (height <= sea_level) ? std::uint8_t{12U} : static_cast<std::uint8_t>(brule.filler_block);
            for (int y = std::max(1, height - 3); y < height; ++y) {
                world_.apply_block_change(protocol::pkt_block_change{wx, static_cast<std::int8_t>(y), wz, static_cast<std::int8_t>(filler), 0});
            }
            world_.apply_block_change(protocol::pkt_block_change{wx, static_cast<std::int8_t>(height), wz, static_cast<std::int8_t>(top_block), 0});

            if (height > sea_level && brule.snow_cover && height + 1 < 127) {
                world_.apply_block_change(protocol::pkt_block_change{wx, static_cast<std::int8_t>(height + 1), wz, 78, 0});  // snow layer
            }
            for (int y = height + 1; y <= sea_level; ++y) {
                world_.apply_block_change(protocol::pkt_block_change{wx, static_cast<std::int8_t>(y), wz, 9, 0});  // still water
            }

            const int sky_start = std::max(height, sea_level) + 1;
            for (int y = sky_start; y < 128; ++y) {
                world_.set_sky_light(wx, y, wz, 15U);
            }
        }
    }

    // Deterministic oak trees strictly inside chunk bounds (lx, lz in [2, 13]).
    const std::int64_t tree_seed = static_cast<std::int64_t>(
        static_cast<std::uint64_t>(seed_) ^
        (static_cast<std::uint64_t>(static_cast<std::uint32_t>(chunk_x)) * 341873128712ULL) ^
        (static_cast<std::uint64_t>(static_cast<std::uint32_t>(chunk_z)) * 132897987541ULL));
    rng::java_random tree_rng(tree_seed);
    const int attempts = tree_rng.next_int(3);
    for (int t = 0; t < attempts; ++t) {
        const int lx = 2 + tree_rng.next_int(12);
        const int lz = 2 + tree_rng.next_int(12);
        const std::int32_t wx = ox + lx;
        const std::int32_t wz = oz + lz;
        int ground_y = -1;
        for (int y = 115; y > sea_level; --y) {
            if (world_.get_block_id(wx, y, wz) == 2U) {
                ground_y = y;
                break;
            }
        }
        if (ground_y < 0) continue;
        const int trunk_h = 4 + tree_rng.next_int(2);
        for (int ly = ground_y + trunk_h - 2; ly <= ground_y + trunk_h + 1; ++ly) {
            const int rad = (ly >= ground_y + trunk_h) ? 1 : 2;
            for (int dz = -rad; dz <= rad; ++dz) {
                for (int dx = -rad; dx <= rad; ++dx) {
                    if (std::abs(dx) == rad && std::abs(dz) == rad && ly > ground_y + trunk_h - 1) continue;
                    if (world_.get_block_id(wx + dx, ly, wz + dz) == 0U) {
                        world_.apply_block_change(protocol::pkt_block_change{
                            wx + dx, static_cast<std::int8_t>(ly), wz + dz, 18, 0});  // leaves
                    }
                }
            }
        }
        for (int ty = ground_y + 1; ty <= ground_y + trunk_h; ++ty) {
            world_.apply_block_change(protocol::pkt_block_change{
                wx, static_cast<std::int8_t>(ty), wz, 17, 0});  // oak log
        }
    }

    // Deterministic underground ore veins (coal=16, iron=15, gold=14, diamond=56) and small pockets.
    auto place_ore_cluster = [&](std::int8_t block_id, int count, int min_y, int max_y) {
        for (int i = 0; i < count; ++i) {
            const int ox_ = tree_rng.next_int(16);
            const int oz_ = tree_rng.next_int(16);
            const int span = std::max(1, max_y - min_y);
            const int oy_ = min_y + tree_rng.next_int(span);
            if (world_.get_block_id(ox + ox_, oy_, oz + oz_) == 1U) {
                world_.apply_block_change(protocol::pkt_block_change{
                    ox + ox_, static_cast<std::int8_t>(oy_), oz + oz_, block_id, 0});
            }
        }
    };
    place_ore_cluster(16, 16, 8, 60);   // coal
    place_ore_cluster(15, 10, 4, 52);   // iron
    place_ore_cluster(14, 4, 4, 28);    // gold
    place_ore_cluster(56, 2, 2, 16);    // diamond
    if (tree_rng.next_int(4) == 0) {
        const int cx = ox + 3 + tree_rng.next_int(10);
        const int cz = oz + 3 + tree_rng.next_int(10);
        const int cy = 14 + tree_rng.next_int(26);
        for (int dy = -2; dy <= 2; ++dy) {
            for (int dz = -2; dz <= 2; ++dz) {
                for (int dx = -2; dx <= 2; ++dx) {
                    if (dx * dx + dy * dy + dz * dz <= 5 && cy + dy >= 2) {
                        world_.apply_block_change(protocol::pkt_block_change{
                            cx + dx, static_cast<std::int8_t>(cy + dy), cz + dz, 0, 0});
                    }
                }
            }
        }
    }
}

bool local_world::save_level_dat(const std::string& world_dir) const {
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(world_dir) / "region", ec);
    if (ec) return false;

    nbt::compound_tag data;
    data["LevelName"] = nbt::tag{level_name_};
    data["RandomSeed"] = nbt::tag{seed_};
    data["Time"] = nbt::tag{world_time_};
    data["SpawnX"] = nbt::tag{spawn_x_};
    data["SpawnY"] = nbt::tag{spawn_y_};
    data["SpawnZ"] = nbt::tag{spawn_z_};
    data["version"] = nbt::tag{std::int32_t{19133}};  // Anvil format

    nbt::compound_tag player_tag;
    if (has_player_pos_) {
        nbt::list_tag pos_list;
        pos_list.element_type = nbt::tag_type::double_val;
        pos_list.elements.push_back(nbt::tag{player_x_});
        pos_list.elements.push_back(nbt::tag{player_y_});
        pos_list.elements.push_back(nbt::tag{player_z_});
        player_tag["Pos"] = nbt::tag{std::move(pos_list)};
    }
    nbt::list_tag inv_list;
    inv_list.element_type = nbt::tag_type::compound;
    for (std::size_t i = 0; i < hotbar::slot_count; ++i) {
        const auto& s = hotbar_.at(i);
        if (s.empty()) continue;
        nbt::compound_tag item_tag;
        item_tag["Slot"] = nbt::tag{static_cast<std::int8_t>(i)};
        item_tag["id"] = nbt::tag{s.item_id};
        item_tag["Count"] = nbt::tag{static_cast<std::int8_t>(s.count)};
        item_tag["Damage"] = nbt::tag{s.damage};
        inv_list.elements.push_back(nbt::tag{std::move(item_tag)});
    }
    player_tag["Inventory"] = nbt::tag{std::move(inv_list)};
    data["Player"] = nbt::tag{std::move(player_tag)};

    nbt::compound_tag root_comp;
    root_comp["Data"] = nbt::tag{std::move(data)};
    const nbt::named_tag root{"", nbt::tag{std::move(root_comp)}};

    const auto raw = nbt::encode_nbt(root);
    if (!raw.has_value()) return false;
    const auto gz = nbt::compress_bytes(*raw, nbt::compression_format::gzip);
    if (!gz.has_value()) return false;

    return write_all_bytes((std::filesystem::path(world_dir) / "level.dat").string(), *gz);
}

bool local_world::load_level_dat(const std::string& world_dir) {
    const auto gz = read_all_bytes((std::filesystem::path(world_dir) / "level.dat").string());
    if (!gz.has_value()) return false;

    const auto raw = nbt::decompress_bytes(*gz, nbt::compression_format::gzip);
    if (!raw.has_value()) return false;

    const auto root = nbt::decode_nbt(*raw);
    if (!root.has_value()) return false;

    const auto* root_comp = std::get_if<nbt::compound_tag>(&root->root.value);
    if (!root_comp) return false;
    const auto* data_val = find_in_compound(*root_comp, "Data");
    if (!data_val) return false;
    const auto* data = std::get_if<nbt::compound_tag>(&data_val->value);
    if (!data) return false;

    if (const auto* v = find_in_compound(*data, "LevelName")) {
        if (const auto* s = std::get_if<std::string>(&v->value)) level_name_ = *s;
    }
    if (const auto* v = find_in_compound(*data, "RandomSeed")) {
        if (const auto* i = std::get_if<std::int64_t>(&v->value)) seed_ = *i;
    }
    if (const auto* v = find_in_compound(*data, "Time")) {
        if (const auto* i = std::get_if<std::int64_t>(&v->value)) world_time_ = *i;
    }
    if (const auto* v = find_in_compound(*data, "SpawnX")) {
        if (const auto* i = std::get_if<std::int32_t>(&v->value)) spawn_x_ = *i;
    }
    if (const auto* v = find_in_compound(*data, "SpawnY")) {
        if (const auto* i = std::get_if<std::int32_t>(&v->value)) spawn_y_ = *i;
    }
    if (const auto* v = find_in_compound(*data, "SpawnZ")) {
        if (const auto* i = std::get_if<std::int32_t>(&v->value)) spawn_z_ = *i;
    }
    if (const auto* p_val = find_in_compound(*data, "Player")) {
        if (const auto* p_comp = std::get_if<nbt::compound_tag>(&p_val->value)) {
            if (const auto* pos_val = find_in_compound(*p_comp, "Pos")) {
                if (const auto* pos = std::get_if<nbt::list_tag>(&pos_val->value);
                    pos && pos->elements.size() == 3U) {
                    const auto* px = std::get_if<double>(&pos->elements[0].value);
                    const auto* py = std::get_if<double>(&pos->elements[1].value);
                    const auto* pz = std::get_if<double>(&pos->elements[2].value);
                    if (px && py && pz) {
                        set_player_pos(*px, *py, *pz);
                    }
                }
            }
            if (const auto* inv_val = find_in_compound(*p_comp, "Inventory")) {
                if (const auto* inv = std::get_if<nbt::list_tag>(&inv_val->value)) {
                    for (std::size_t i = 0; i < hotbar::slot_count; ++i) {
                        hotbar_.set_slot(i, item_stack{});
                    }
                    for (const auto& elem : inv->elements) {
                        const auto* item = std::get_if<nbt::compound_tag>(&elem.value);
                        if (!item) continue;
                        const auto* slot_v = find_in_compound(*item, "Slot");
                        const auto* id_v = find_in_compound(*item, "id");
                        const auto* cnt_v = find_in_compound(*item, "Count");
                        const auto* dmg_v = find_in_compound(*item, "Damage");
                        if (!slot_v || !id_v || !cnt_v) continue;
                        const auto* slot_b = std::get_if<std::int8_t>(&slot_v->value);
                        const auto* id_s = std::get_if<std::int16_t>(&id_v->value);
                        const auto* cnt_b = std::get_if<std::int8_t>(&cnt_v->value);
                        const std::int16_t dmg = (dmg_v && std::get_if<std::int16_t>(&dmg_v->value))
                                                     ? *std::get_if<std::int16_t>(&dmg_v->value)
                                                     : std::int16_t{0};
                        if (slot_b && id_s && cnt_b && *slot_b >= 0 &&
                            static_cast<std::size_t>(*slot_b) < hotbar::slot_count && *cnt_b > 0) {
                            hotbar_.set_slot(static_cast<std::size_t>(*slot_b),
                                             item_stack{*id_s, static_cast<std::uint8_t>(*cnt_b), dmg});
                        }
                    }
                }
            }
        }
    }
    return true;
}


void local_world::generate_nether_chunk(std::int32_t chunk_x, std::int32_t chunk_z) {
    world_.apply_pre_chunk(protocol::pkt_pre_chunk{chunk_x, chunk_z, true});
    const auto* col_const = world_.find_chunk(chunk_x, chunk_z);
    if (!col_const) return;
    auto* col = const_cast<chunk_column*>(col_const);

    const std::int64_t cseed =
        seed_ ^ (static_cast<std::int64_t>(chunk_x) * 341873128712LL) ^
        (static_cast<std::int64_t>(chunk_z) * 132897987541LL) ^ 0x4E455448LL;
    rng::java_random rng(cseed);

    for (int lx = 0; lx < 16; ++lx) {
        for (int lz = 0; lz < 16; ++lz) {
            col->set_block(lx, 0, lz, 7, 0);    // floor bedrock
            col->set_block(lx, 127, lz, 7, 0);  // ceiling bedrock
            const int floor_h = 28 + rng.next_int(8);
            const int ceil_h = 96 + rng.next_int(12);
            for (int y = 1; y <= floor_h; ++y) {
                col->set_block(lx, y, lz, 87, 0);  // netherrack
            }
            for (int y = floor_h + 1; y <= 31; ++y) {
                col->set_block(lx, y, lz, 11, 0);  // lava sea
            }
            for (int y = ceil_h; y < 127; ++y) {
                col->set_block(lx, y, lz, 87, 0);
            }
            if (rng.next_int(64) == 0) {
                col->set_block(lx, ceil_h - 1, lz, 89, 0);  // glowstone
                col->set_block_light(lx, ceil_h - 1, lz, 15);
            }
        }
    }
}

void local_world::generate_end_chunk(std::int32_t chunk_x, std::int32_t chunk_z) {
    world_.apply_pre_chunk(protocol::pkt_pre_chunk{chunk_x, chunk_z, true});
    const auto* col_const = world_.find_chunk(chunk_x, chunk_z);
    if (!col_const) return;
    auto* col = const_cast<chunk_column*>(col_const);

    const std::int32_t ox = chunk_x * 16;
    const std::int32_t oz = chunk_z * 16;
    for (int lx = 0; lx < 16; ++lx) {
        for (int lz = 0; lz < 16; ++lz) {
            const double wx = static_cast<double>(ox + lx);
            const double wz = static_cast<double>(oz + lz);
            const double dist = std::sqrt(wx * wx + wz * wz);
            if (dist < 48.0) {
                const int thickness = static_cast<int>(16.0 * (1.0 - dist / 48.0)) + 2;
                for (int y = 60 - thickness; y <= 60; ++y) {
                    col->set_block(lx, y, lz, 121, 0);  // end stone
                }
            }
        }
    }
}

bool local_world::save_chunk_anvil(const std::string& world_dir,
                                   std::int32_t chunk_x,
                                   std::int32_t chunk_z) const {
    const auto* col = world_.find_chunk(chunk_x, chunk_z);
    if (!col) return false;

    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(world_dir) / "region", ec);
    if (ec) return false;

    const std::string mca_path = region_file_path(world_dir, chunk_x, chunk_z);
    storage::anvil_region region;
    if (auto existing = storage::anvil_region::load_file(mca_path)) {
        region = std::move(*existing);
    }

    nbt::list_tag sections_list;
    sections_list.element_type = nbt::tag_type::compound;
    for (std::size_t s = 0; s < chunk_section_count; ++s) {
        if (!col->sections[s].has_value()) continue;
        const auto& sec = *col->sections[s];
        nbt::compound_tag sec_comp;
        sec_comp["Y"] = nbt::tag{static_cast<std::int8_t>(s)};
        sec_comp["Blocks"] = make_byte_array_tag(sec.blocks);
        sec_comp["Data"] = make_byte_array_tag(sec.metadata);
        sec_comp["BlockLight"] = make_byte_array_tag(sec.block_light);
        sec_comp["SkyLight"] = make_byte_array_tag(sec.sky_light);
        if (sec.has_add) {
            sec_comp["Add"] = make_byte_array_tag(sec.add);
        }
        sections_list.elements.push_back(nbt::tag{std::move(sec_comp)});
    }

    nbt::compound_tag level;
    level["xPos"] = nbt::tag{chunk_x};
    level["zPos"] = nbt::tag{chunk_z};
    level["Biomes"] = make_byte_array_tag(col->biomes);
    level["Sections"] = nbt::tag{std::move(sections_list)};

    nbt::list_tag tile_entities;
    tile_entities.element_type = nbt::tag_type::compound;
    auto make_slot_tag = [](std::int8_t slot, const item_stack& st) {
        nbt::compound_tag it;
        it["Slot"] = nbt::tag{slot};
        it["id"] = nbt::tag{st.item_id};
        it["Count"] = nbt::tag{static_cast<std::int8_t>(st.count)};
        it["Damage"] = nbt::tag{st.damage};
        return nbt::tag{std::move(it)};
    };
    for (const auto& kv : furnaces_) {
        const auto [fx, fy, fz] = kv.first;
        const auto fcx = fx >= 0 ? fx / 16 : (fx - 15) / 16;
        const auto fcz = fz >= 0 ? fz / 16 : (fz - 15) / 16;
        if (fcx != chunk_x || fcz != chunk_z) continue;
        const auto& fs = kv.second;
        nbt::compound_tag te;
        te["id"] = nbt::tag{std::string{"Furnace"}};
        te["x"] = nbt::tag{fx};
        te["y"] = nbt::tag{fy};
        te["z"] = nbt::tag{fz};
        te["BurnTime"] = nbt::tag{static_cast<std::int16_t>(fs.burn_time_remaining)};
        te["CookTime"] = nbt::tag{static_cast<std::int16_t>(fs.cook_time)};
        nbt::list_tag items;
        items.element_type = nbt::tag_type::compound;
        if (!fs.input.empty()) items.elements.push_back(make_slot_tag(0, fs.input));
        if (!fs.fuel.empty()) items.elements.push_back(make_slot_tag(1, fs.fuel));
        if (!fs.output.empty()) items.elements.push_back(make_slot_tag(2, fs.output));
        te["Items"] = nbt::tag{std::move(items)};
        tile_entities.elements.push_back(nbt::tag{std::move(te)});
    }
    for (const auto& kv : chests_) {
        const auto [cx, cy, cz] = kv.first;
        const auto ccx = cx >= 0 ? cx / 16 : (cx - 15) / 16;
        const auto ccz = cz >= 0 ? cz / 16 : (cz - 15) / 16;
        if (ccx != chunk_x || ccz != chunk_z) continue;
        const auto& cs = kv.second;
        nbt::compound_tag te;
        te["id"] = nbt::tag{std::string{"Chest"}};
        te["x"] = nbt::tag{cx};
        te["y"] = nbt::tag{cy};
        te["z"] = nbt::tag{cz};
        nbt::list_tag items;
        items.element_type = nbt::tag_type::compound;
        for (std::size_t slot = 0; slot < cs.slots.size(); ++slot) {
            if (!cs.slots[slot].empty()) {
                items.elements.push_back(make_slot_tag(static_cast<std::int8_t>(slot), cs.slots[slot]));
            }
        }
        te["Items"] = nbt::tag{std::move(items)};
        tile_entities.elements.push_back(nbt::tag{std::move(te)});
    }
    for (const auto& kv : signs_) {
        const auto [sx, sy, sz] = kv.first;
        const std::int32_t scx = sx < 0 ? (sx - 15) / 16 : sx / 16;
        const std::int32_t scz = sz < 0 ? (sz - 15) / 16 : sz / 16;
        if (scx != chunk_x || scz != chunk_z) continue;
        nbt::compound_tag te;
        te["id"] = nbt::tag{std::string{"Sign"}};
        te["x"] = nbt::tag{sx};
        te["y"] = nbt::tag{sy};
        te["z"] = nbt::tag{sz};
        te["Text1"] = nbt::tag{kv.second.lines[0].substr(0, 15)};
        te["Text2"] = nbt::tag{kv.second.lines[1].substr(0, 15)};
        te["Text3"] = nbt::tag{kv.second.lines[2].substr(0, 15)};
        te["Text4"] = nbt::tag{kv.second.lines[3].substr(0, 15)};
        tile_entities.elements.push_back(nbt::tag{std::move(te)});
    }
    for (const auto& kv : spawners_) {
        const auto [sx, sy, sz] = kv.first;
        const std::int32_t scx = sx < 0 ? (sx - 15) / 16 : sx / 16;
        const std::int32_t scz = sz < 0 ? (sz - 15) / 16 : sz / 16;
        if (scx != chunk_x || scz != chunk_z) continue;
        nbt::compound_tag te;
        te["id"] = nbt::tag{std::string{"MobSpawner"}};
        te["x"] = nbt::tag{sx};
        te["y"] = nbt::tag{sy};
        te["z"] = nbt::tag{sz};
        te["EntityId"] = nbt::tag{kv.second.entity_id};
        te["Delay"] = nbt::tag{kv.second.delay};
        tile_entities.elements.push_back(nbt::tag{std::move(te)});
    }
    for (const auto& kv : note_blocks_) {
        const auto [nx, ny, nz] = kv.first;
        const std::int32_t ncx = nx < 0 ? (nx - 15) / 16 : nx / 16;
        const std::int32_t ncz = nz < 0 ? (nz - 15) / 16 : nz / 16;
        if (ncx != chunk_x || ncz != chunk_z) continue;
        nbt::compound_tag te;
        te["id"] = nbt::tag{std::string{"Music"}};
        te["x"] = nbt::tag{nx};
        te["y"] = nbt::tag{ny};
        te["z"] = nbt::tag{nz};
        te["note"] = nbt::tag{static_cast<std::int8_t>(kv.second.note)};
        tile_entities.elements.push_back(nbt::tag{std::move(te)});
    }
    for (const auto& kv : pistons_) {
        const auto [px, py, pz] = kv.first;
        const std::int32_t pcx = px < 0 ? (px - 15) / 16 : px / 16;
        const std::int32_t pcz = pz < 0 ? (pz - 15) / 16 : pz / 16;
        if (pcx != chunk_x || pcz != chunk_z) continue;
        nbt::compound_tag te;
        te["id"] = nbt::tag{std::string{"Piston"}};
        te["x"] = nbt::tag{px};
        te["y"] = nbt::tag{py};
        te["z"] = nbt::tag{pz};
        te["blockId"] = nbt::tag{kv.second.block_id};
        te["blockData"] = nbt::tag{kv.second.block_data};
        te["facing"] = nbt::tag{kv.second.facing};
        te["extending"] = nbt::tag{static_cast<std::int8_t>(kv.second.extending ? 1 : 0)};
        te["progress"] = nbt::tag{kv.second.progress};
        tile_entities.elements.push_back(nbt::tag{std::move(te)});
    }
    for (const auto& kv : dispensers_) {
        const auto [dx, dy, dz] = kv.first;
        const std::int32_t dcx = dx < 0 ? (dx - 15) / 16 : dx / 16;
        const std::int32_t dcz = dz < 0 ? (dz - 15) / 16 : dz / 16;
        if (dcx != chunk_x || dcz != chunk_z) continue;
        nbt::compound_tag te;
        te["id"] = nbt::tag{std::string{"Trap"}};
        te["x"] = nbt::tag{dx};
        te["y"] = nbt::tag{dy};
        te["z"] = nbt::tag{dz};
        nbt::list_tag items{nbt::tag_type::compound, {}};
        for (std::size_t s = 0; s < kv.second.slots.size(); ++s) {
            const auto& st = kv.second.slots[s];
            if (st.empty()) continue;
            nbt::compound_tag it;
            it["Slot"] = nbt::tag{static_cast<std::int8_t>(s)};
            it["id"] = nbt::tag{st.item_id};
            it["Count"] = nbt::tag{static_cast<std::int8_t>(st.count)};
            it["Damage"] = nbt::tag{st.damage};
            items.elements.push_back(nbt::tag{std::move(it)});
        }
        te["Items"] = nbt::tag{std::move(items)};
        tile_entities.elements.push_back(nbt::tag{std::move(te)});
    }
    for (const auto& kv : brewing_stands_) {
        const auto [bx, by, bz] = kv.first;
        const std::int32_t bcx = bx < 0 ? (bx - 15) / 16 : bx / 16;
        const std::int32_t bcz = bz < 0 ? (bz - 15) / 16 : bz / 16;
        if (bcx != chunk_x || bcz != chunk_z) continue;
        nbt::compound_tag te;
        te["id"] = nbt::tag{std::string{"Cauldron"}};
        te["x"] = nbt::tag{bx};
        te["y"] = nbt::tag{by};
        te["z"] = nbt::tag{bz};
        te["BrewTime"] = nbt::tag{static_cast<std::int32_t>(kv.second.brew_time)};
        nbt::list_tag items{nbt::tag_type::compound, {}};
        for (std::size_t s = 0; s < 3; ++s) {
            if (kv.second.bottle_damage[s] < 0) continue;
            nbt::compound_tag it;
            it["Slot"] = nbt::tag{static_cast<std::int8_t>(s)};
            it["id"] = nbt::tag{static_cast<std::int16_t>(373)};
            it["Count"] = nbt::tag{static_cast<std::int8_t>(1)};
            it["Damage"] = nbt::tag{kv.second.bottle_damage[s]};
            items.elements.push_back(nbt::tag{std::move(it)});
        }
        if (kv.second.ingredient_id >= 0) {
            nbt::compound_tag it;
            it["Slot"] = nbt::tag{static_cast<std::int8_t>(3)};
            it["id"] = nbt::tag{kv.second.ingredient_id};
            it["Count"] = nbt::tag{static_cast<std::int8_t>(1)};
            it["Damage"] = nbt::tag{static_cast<std::int16_t>(0)};
            items.elements.push_back(nbt::tag{std::move(it)});
        }
        te["Items"] = nbt::tag{std::move(items)};
        tile_entities.elements.push_back(nbt::tag{std::move(te)});
    }
    for (const auto& kv : record_players_) {
        const auto [bx, by, bz] = kv.first;
        const std::int32_t bcx = bx < 0 ? (bx - 15) / 16 : bx / 16;
        const std::int32_t bcz = bz < 0 ? (bz - 15) / 16 : bz / 16;
        if (bcx != chunk_x || bcz != chunk_z) continue;
        nbt::compound_tag te;
        te["id"] = nbt::tag{std::string{"RecordPlayer"}};
        te["x"] = nbt::tag{bx};
        te["y"] = nbt::tag{by};
        te["z"] = nbt::tag{bz};
        te["Record"] = nbt::tag{kv.second.record_item_id};
        tile_entities.elements.push_back(nbt::tag{std::move(te)});
    }
    for (const auto& kv : enchant_tables_) {
        const auto [bx, by, bz] = kv.first;
        const std::int32_t bcx = bx < 0 ? (bx - 15) / 16 : bx / 16;
        const std::int32_t bcz = bz < 0 ? (bz - 15) / 16 : bz / 16;
        if (bcx != chunk_x || bcz != chunk_z) continue;
        nbt::compound_tag te;
        te["id"] = nbt::tag{std::string{"EnchantTable"}};
        te["x"] = nbt::tag{bx};
        te["y"] = nbt::tag{by};
        te["z"] = nbt::tag{bz};
        tile_entities.elements.push_back(nbt::tag{std::move(te)});
    }
    for (const auto& kv : end_portals_) {
        const auto [bx, by, bz] = kv.first;
        const std::int32_t bcx = bx < 0 ? (bx - 15) / 16 : bx / 16;
        const std::int32_t bcz = bz < 0 ? (bz - 15) / 16 : bz / 16;
        if (bcx != chunk_x || bcz != chunk_z) continue;
        nbt::compound_tag te;
        te["id"] = nbt::tag{std::string{"Airportal"}};
        te["x"] = nbt::tag{bx};
        te["y"] = nbt::tag{by};
        te["z"] = nbt::tag{bz};
        tile_entities.elements.push_back(nbt::tag{std::move(te)});
    }
    if (!tile_entities.elements.empty()) {
        level["TileEntities"] = nbt::tag{std::move(tile_entities)};
    }

    nbt::compound_tag root_comp;
    root_comp["Level"] = nbt::tag{std::move(level)};
    const nbt::named_tag chunk_nbt{"", nbt::tag{std::move(root_comp)}};

    if (!region.set_chunk_nbt(mod_32(chunk_x), mod_32(chunk_z), chunk_nbt)) {
        return false;
    }
    return region.save_file(mca_path);
}

bool local_world::load_chunk_anvil(const std::string& world_dir,
                                   std::int32_t chunk_x,
                                   std::int32_t chunk_z) {
    const std::string mca_path = region_file_path(world_dir, chunk_x, chunk_z);
    const auto region = storage::anvil_region::load_file(mca_path);
    if (!region.has_value()) return false;

    const auto chunk_nbt = region->get_chunk_nbt(mod_32(chunk_x), mod_32(chunk_z));
    if (!chunk_nbt.has_value()) return false;

    const auto* root_comp = std::get_if<nbt::compound_tag>(&chunk_nbt->root.value);
    if (!root_comp) return false;
    const auto* level_val = find_in_compound(*root_comp, "Level");
    if (!level_val) return false;
    const auto* level = std::get_if<nbt::compound_tag>(&level_val->value);
    if (!level) return false;

    world_.apply_pre_chunk(protocol::pkt_pre_chunk{chunk_x, chunk_z, true});
    const auto* col_const = world_.find_chunk(chunk_x, chunk_z);
    if (!col_const) return false;
    auto* col = const_cast<chunk_column*>(col_const);

    (void)copy_byte_array_tag(*level, "Biomes", col->biomes);

    if (const auto* secs_val = find_in_compound(*level, "Sections")) {
        if (const auto* secs = std::get_if<nbt::list_tag>(&secs_val->value)) {
            for (const auto& elem : secs->elements) {
                const auto* sc = std::get_if<nbt::compound_tag>(&elem.value);
                if (!sc) continue;
                const auto* y_val = find_in_compound(*sc, "Y");
                if (!y_val) continue;
                const auto* y_byte = std::get_if<std::int8_t>(&y_val->value);
                if (!y_byte || *y_byte < 0 || static_cast<std::size_t>(*y_byte) >= chunk_section_count) {
                    continue;
                }
                auto& sec = col->sections[static_cast<std::size_t>(*y_byte)].emplace();
                (void)copy_byte_array_tag(*sc, "Blocks", sec.blocks);
                (void)copy_byte_array_tag(*sc, "Data", sec.metadata);
                (void)copy_byte_array_tag(*sc, "BlockLight", sec.block_light);
                (void)copy_byte_array_tag(*sc, "SkyLight", sec.sky_light);
                sec.has_add = copy_byte_array_tag(*sc, "Add", sec.add);
            }
        }
    }
    if (const auto* te_val = find_in_compound(*level, "TileEntities")) {
        if (const auto* tes = std::get_if<nbt::list_tag>(&te_val->value)) {
            for (const auto& elem : tes->elements) {
                const auto* te = std::get_if<nbt::compound_tag>(&elem.value);
                if (!te) continue;
                const auto* id_val = find_in_compound(*te, "id");
                const auto* id_str = id_val ? std::get_if<std::string>(&id_val->value) : nullptr;
                if (!id_str) continue;
                const auto* xv = find_in_compound(*te, "x");
                const auto* yv = find_in_compound(*te, "y");
                const auto* zv = find_in_compound(*te, "z");
                const auto* xp = xv ? std::get_if<std::int32_t>(&xv->value) : nullptr;
                const auto* yp = yv ? std::get_if<std::int32_t>(&yv->value) : nullptr;
                const auto* zp = zv ? std::get_if<std::int32_t>(&zv->value) : nullptr;
                if (!xp || !yp || !zp) continue;
                if (*id_str == "Sign") {
                    sign_state ss;
                    const char* keys[4] = {"Text1", "Text2", "Text3", "Text4"};
                    for (std::size_t i = 0; i < 4; ++i) {
                        if (const auto* tv = find_in_compound(*te, keys[i])) {
                            if (const auto* ts = std::get_if<std::string>(&tv->value)) {
                                ss.lines[i] = ts->substr(0, 15);
                            }
                        }
                    }
                    signs_[furnace_key{*xp, *yp, *zp}] = std::move(ss);
                    continue;
                }
                if (*id_str == "MobSpawner") {
                    mob_spawner_state ms;
                    if (const auto* ev = find_in_compound(*te, "EntityId")) {
                        if (const auto* es = std::get_if<std::string>(&ev->value)) {
                            ms.entity_id = *es;
                        }
                    }
                    if (const auto* dv = find_in_compound(*te, "Delay")) {
                        if (const auto* dp = std::get_if<std::int16_t>(&dv->value)) {
                            ms.delay = *dp;
                        }
                    }
                    spawners_[furnace_key{*xp, *yp, *zp}] = std::move(ms);
                    continue;
                }
                if (*id_str == "Music") {
                    note_block_state ns;
                    if (const auto* nv = find_in_compound(*te, "note")) {
                        if (const auto* np = std::get_if<std::int8_t>(&nv->value)) {
                            ns.note = static_cast<std::uint8_t>(*np);
                        }
                    }
                    note_blocks_[furnace_key{*xp, *yp, *zp}] = ns;
                    continue;
                }
                if (*id_str == "Piston") {
                    piston_state ps;
                    if (const auto* v = find_in_compound(*te, "blockId"))
                        if (const auto* p = std::get_if<std::int32_t>(&v->value)) ps.block_id = *p;
                    if (const auto* v = find_in_compound(*te, "blockData"))
                        if (const auto* p = std::get_if<std::int32_t>(&v->value)) ps.block_data = *p;
                    if (const auto* v = find_in_compound(*te, "facing"))
                        if (const auto* p = std::get_if<std::int32_t>(&v->value)) ps.facing = *p;
                    if (const auto* v = find_in_compound(*te, "extending"))
                        if (const auto* p = std::get_if<std::int8_t>(&v->value)) ps.extending = (*p != 0);
                    if (const auto* v = find_in_compound(*te, "progress"))
                        if (const auto* p = std::get_if<float>(&v->value)) ps.progress = *p;
                    pistons_[furnace_key{*xp, *yp, *zp}] = ps;
                    continue;
                }
                if (*id_str == "Trap") {
                    dispenser_state ds;
                    if (const auto* items_val = find_in_compound(*te, "Items")) {
                        if (const auto* items = std::get_if<nbt::list_tag>(&items_val->value)) {
                            for (const auto& ie : items->elements) {
                                const auto* ic = std::get_if<nbt::compound_tag>(&ie.value);
                                if (!ic) continue;
                                const auto* sv = find_in_compound(*ic, "Slot");
                                const auto* iv = find_in_compound(*ic, "id");
                                const auto* cv = find_in_compound(*ic, "Count");
                                const auto* dv = find_in_compound(*ic, "Damage");
                                const auto* sp = sv ? std::get_if<std::int8_t>(&sv->value) : nullptr;
                                const auto* ip = iv ? std::get_if<std::int16_t>(&iv->value) : nullptr;
                                const auto* cp = cv ? std::get_if<std::int8_t>(&cv->value) : nullptr;
                                if (!sp || !ip || !cp || *sp < 0 || *sp >= 9) continue;
                                const std::int16_t dmg = (dv && std::get_if<std::int16_t>(&dv->value))
                                                             ? *std::get_if<std::int16_t>(&dv->value)
                                                             : 0;
                                ds.slots[static_cast<std::size_t>(*sp)] = item_stack{*ip, static_cast<std::uint8_t>(*cp), dmg};
                            }
                        }
                    }
                    dispensers_[furnace_key{*xp, *yp, *zp}] = ds;
                    continue;
                }
                if (*id_str == "RecordPlayer") {
                    record_player_state rp;
                    if (const auto* rv = find_in_compound(*te, "Record"))
                        if (const auto* rptr = std::get_if<std::int32_t>(&rv->value)) rp.record_item_id = *rptr;
                    record_players_[furnace_key{*xp, *yp, *zp}] = rp;
                    continue;
                }
                if (*id_str == "EnchantTable") {
                    enchant_tables_[furnace_key{*xp, *yp, *zp}] = enchant_table_state{};
                    continue;
                }
                if (*id_str == "Airportal") {
                    end_portals_[furnace_key{*xp, *yp, *zp}] = end_portal_state{};
                    continue;
                }
                if (*id_str == "Cauldron") {
                    brewing_stand_state bs;
                    if (const auto* bv = find_in_compound(*te, "BrewTime"))
                        if (const auto* bp = std::get_if<std::int32_t>(&bv->value)) bs.brew_time = *bp;
                    if (const auto* items_val = find_in_compound(*te, "Items")) {
                        if (const auto* items = std::get_if<nbt::list_tag>(&items_val->value)) {
                            for (const auto& ie : items->elements) {
                                const auto* ic = std::get_if<nbt::compound_tag>(&ie.value);
                                if (!ic) continue;
                                const auto* sv = find_in_compound(*ic, "Slot");
                                const auto* iv = find_in_compound(*ic, "id");
                                const auto* dv = find_in_compound(*ic, "Damage");
                                const auto* sp = sv ? std::get_if<std::int8_t>(&sv->value) : nullptr;
                                const auto* ip = iv ? std::get_if<std::int16_t>(&iv->value) : nullptr;
                                if (!sp || !ip) continue;
                                const std::int16_t dmg = (dv && std::get_if<std::int16_t>(&dv->value))
                                                             ? *std::get_if<std::int16_t>(&dv->value)
                                                             : 0;
                                if (*sp >= 0 && *sp < 3) {
                                    bs.bottle_damage[static_cast<std::size_t>(*sp)] = dmg;
                                } else if (*sp == 3) {
                                    bs.ingredient_id = *ip;
                                }
                            }
                        }
                    }
                    brewing_stands_[furnace_key{*xp, *yp, *zp}] = bs;
                    continue;
                }
                if (*id_str != "Furnace" && *id_str != "Chest") continue;
                if (*id_str == "Chest") {
                    chest_state cs;
                    if (const auto* items_val = find_in_compound(*te, "Items")) {
                        if (const auto* items = std::get_if<nbt::list_tag>(&items_val->value)) {
                            for (const auto& ielem : items->elements) {
                                const auto* it = std::get_if<nbt::compound_tag>(&ielem.value);
                                if (!it) continue;
                                const auto* sv = find_in_compound(*it, "Slot");
                                const auto* iiv = find_in_compound(*it, "id");
                                const auto* cnv = find_in_compound(*it, "Count");
                                const auto* dmv = find_in_compound(*it, "Damage");
                                const auto* sp = sv ? std::get_if<std::int8_t>(&sv->value) : nullptr;
                                const auto* iip = iiv ? std::get_if<std::int16_t>(&iiv->value) : nullptr;
                                const auto* cnp = cnv ? std::get_if<std::int8_t>(&cnv->value) : nullptr;
                                const auto* dmp = dmv ? std::get_if<std::int16_t>(&dmv->value) : nullptr;
                                if (!sp || !iip || !cnp || *cnp <= 0 || *sp < 0 || *sp >= 27) continue;
                                cs.slots[static_cast<std::size_t>(*sp)] = item_stack{
                                    *iip, static_cast<std::uint8_t>(*cnp), dmp ? *dmp : std::int16_t{0}};
                            }
                        }
                    }
                    chests_[std::make_tuple(*xp, *yp, *zp)] = cs;
                    continue;
                }
                furnace_state fs;
                if (const auto* bv = find_in_compound(*te, "BurnTime")) {
                    if (const auto* bp = std::get_if<std::int16_t>(&bv->value)) {
                        fs.burn_time_remaining = static_cast<int>(*bp);
                    }
                }
                if (const auto* cv = find_in_compound(*te, "CookTime")) {
                    if (const auto* cp = std::get_if<std::int16_t>(&cv->value)) {
                        fs.cook_time = static_cast<int>(*cp);
                    }
                }
                if (const auto* items_val = find_in_compound(*te, "Items")) {
                    if (const auto* items = std::get_if<nbt::list_tag>(&items_val->value)) {
                        for (const auto& ielem : items->elements) {
                            const auto* it = std::get_if<nbt::compound_tag>(&ielem.value);
                            if (!it) continue;
                            const auto* sv = find_in_compound(*it, "Slot");
                            const auto* iiv = find_in_compound(*it, "id");
                            const auto* cnv = find_in_compound(*it, "Count");
                            const auto* dmv = find_in_compound(*it, "Damage");
                            const auto* sp = sv ? std::get_if<std::int8_t>(&sv->value) : nullptr;
                            const auto* iip = iiv ? std::get_if<std::int16_t>(&iiv->value) : nullptr;
                            const auto* cnp = cnv ? std::get_if<std::int8_t>(&cnv->value) : nullptr;
                            const auto* dmp = dmv ? std::get_if<std::int16_t>(&dmv->value) : nullptr;
                            if (!sp || !iip || !cnp || *cnp <= 0) continue;
                            const item_stack st{*iip, static_cast<std::uint8_t>(*cnp), dmp ? *dmp : std::int16_t{0}};
                            if (*sp == 0) fs.input = st;
                            else if (*sp == 1) fs.fuel = st;
                            else if (*sp == 2) fs.output = st;
                        }
                    }
                }
                furnaces_[std::make_tuple(*xp, *yp, *zp)] = fs;
            }
        }
    }
    return true;
}


std::optional<local_world::furnace_key> local_world::find_double_chest_partner(
    std::int32_t x, std::int32_t y, std::int32_t z) const noexcept {
    constexpr std::int32_t offsets[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (const auto& off : offsets) {
        const auto nx = x + off[0];
        const auto nz = z + off[1];
        if (world_.get_block_id(nx, y, nz) == 54U) {
            return furnace_key{nx, y, nz};
        }
    }
    return std::nullopt;
}

}  // namespace mc125::world
