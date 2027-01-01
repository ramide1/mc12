#include "mc125/render/chunk_mesher.h"

#include "mc125/registries/blocks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace mc125::render {

namespace {

struct face_desc {
    block_face face;
    int dx;
    int dy;
    int dz;
    std::uint8_t shade;
    std::array<std::array<float, 3>, 4> corners;
};

constexpr std::array<face_desc, 6> all_faces{{
    {block_face::neg_x, -1, 0, 0, 153, {{{0, 0, 0}, {0, 0, 1}, {0, 1, 1}, {0, 1, 0}}}},
    {block_face::pos_x,  1, 0, 0, 153, {{{1, 0, 1}, {1, 0, 0}, {1, 1, 0}, {1, 1, 1}}}},
    {block_face::neg_y,  0, -1, 0, 128, {{{0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {0, 0, 1}}}},
    {block_face::pos_y,  0,  1, 0, 255, {{{0, 1, 1}, {1, 1, 1}, {1, 1, 0}, {0, 1, 0}}}},
    {block_face::neg_z,  0, 0, -1, 204, {{{1, 0, 0}, {0, 0, 0}, {0, 1, 0}, {1, 1, 0}}}},
    {block_face::pos_z,  0, 0,  1, 204, {{{0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}}}},
}};

struct corner_light {
    std::uint8_t block_light{0};
    std::uint8_t sky_light{15};
    float ao{1.0F};
    std::uint8_t shade{255};
};

constexpr int cache_dim = 18;
constexpr std::size_t cache_vol = static_cast<std::size_t>(cache_dim * cache_dim * cache_dim);

struct section_neighbor_cache {
    std::array<std::uint16_t, cache_vol> block_ids{};
    std::array<std::uint8_t, cache_vol> block_light{};
    std::array<std::uint8_t, cache_vol> sky_light{};

    static constexpr std::size_t idx(int px, int py, int pz) noexcept {
        return static_cast<std::size_t>((py * cache_dim + pz) * cache_dim + px);
    }

    // lx, ly, lz are in [-1, 16] relative to the current 16x16x16 section origin.
    [[nodiscard]] std::uint16_t get_block_id(int lx, int ly, int lz) const noexcept {
        return block_ids[idx(lx + 1, ly + 1, lz + 1)];
    }
    [[nodiscard]] std::uint8_t get_block_light(int lx, int ly, int lz) const noexcept {
        return block_light[idx(lx + 1, ly + 1, lz + 1)];
    }
    [[nodiscard]] std::uint8_t get_sky_light(int lx, int ly, int lz) const noexcept {
        return sky_light[idx(lx + 1, ly + 1, lz + 1)];
    }
};

void fill_section_cache(section_neighbor_cache& cache,
                        const world::world_cache& world,
                        std::int32_t chunk_x,
                        std::int32_t chunk_z,
                        const world::chunk_column* col,
                        int base_y) noexcept {
    // Cache 3x3 column pointers once per section to avoid repeated std::map lookups.
    std::array<const world::chunk_column*, 9> cols{};
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dx = -1; dx <= 1; ++dx) {
            cols[static_cast<std::size_t>((dz + 1) * 3 + (dx + 1))] =
                (dx == 0 && dz == 0) ? col : world.find_chunk(chunk_x + dx, chunk_z + dz);
        }
    }

    for (int py = 0; py < cache_dim; ++py) {
        const int wy = base_y + (py - 1);
        const bool y_valid = (wy >= 0 && wy < 256);
        for (int pz = 0; pz < cache_dim; ++pz) {
            const int lz_raw = pz - 1;
            const int cz_off = (lz_raw < 0) ? -1 : ((lz_raw >= 16) ? 1 : 0);
            const int clz = lz_raw - cz_off * 16;
            for (int px = 0; px < cache_dim; ++px) {
                const std::size_t out_i = section_neighbor_cache::idx(px, py, pz);
                if (!y_valid) {
                    cache.block_ids[out_i] = 0U;
                    cache.block_light[out_i] = 0U;
                    cache.sky_light[out_i] = (wy >= 256) ? 15U : 0U;
                    continue;
                }
                const int lx_raw = px - 1;
                const int cx_off = (lx_raw < 0) ? -1 : ((lx_raw >= 16) ? 1 : 0);
                const int clx = lx_raw - cx_off * 16;
                const auto* src = cols[static_cast<std::size_t>((cz_off + 1) * 3 + (cx_off + 1))];
                if (src == nullptr) {
                    cache.block_ids[out_i] = 0U;
                    cache.block_light[out_i] = 0U;
                    cache.sky_light[out_i] = 15U;
                    continue;
                }
                cache.block_ids[out_i] = src->get_block_id(clx, wy, clz);
                cache.block_light[out_i] = src->get_block_light(clx, wy, clz);
                cache.sky_light[out_i] = src->get_sky_light(clx, wy, clz);
            }
        }
    }
}

bool is_opaque(const section_neighbor_cache& cache,
               int lx, int ly, int lz) noexcept {
    return registries::get_block_info(cache.get_block_id(lx, ly, lz)).opaque;
}

std::uint8_t compute_final_shade(std::uint8_t face_shade, float avg_block, float avg_sky,
                                 float ao) noexcept {
    const float effective = std::clamp(std::max(avg_block, avg_sky), 0.0F, 15.0F);
    const float light_factor = 0.05F + 0.95F * (effective / 15.0F);
    const float raw = static_cast<float>(face_shade) * light_factor * ao;
    return static_cast<std::uint8_t>(std::clamp(std::lround(raw), 0L, 255L));
}

corner_light sample_corner_light(const section_neighbor_cache& cache,
                                 int lx, int ly, int lz,
                                 const face_desc& f,
                                 const std::array<float, 3>& corner,
                                 bool smooth_lighting) noexcept {
    const int nx = lx + f.dx;
    const int ny = ly + f.dy;
    const int nz = lz + f.dz;

    const std::uint8_t c_bl = cache.get_block_light(nx, ny, nz);
    const std::uint8_t c_sl = cache.get_sky_light(nx, ny, nz);

    if (!smooth_lighting) {
        return corner_light{
            c_bl,
            c_sl,
            1.0F,
            compute_final_shade(f.shade, static_cast<float>(c_bl), static_cast<float>(c_sl), 1.0F)};
    }

    // Build two tangent offsets in the face plane from corner coordinates (0 -> -1, 1 -> +1).
    int t1x = 0, t1y = 0, t1z = 0;
    int t2x = 0, t2y = 0, t2z = 0;
    if (f.dx != 0) {
        t1y = (corner[1] > 0.5F) ? 1 : -1;
        t2z = (corner[2] > 0.5F) ? 1 : -1;
    } else if (f.dy != 0) {
        t1x = (corner[0] > 0.5F) ? 1 : -1;
        t2z = (corner[2] > 0.5F) ? 1 : -1;
    } else {
        t1x = (corner[0] > 0.5F) ? 1 : -1;
        t2y = (corner[1] > 0.5F) ? 1 : -1;
    }

    const int s1x = nx + t1x, s1y = ny + t1y, s1z = nz + t1z;
    const int s2x = nx + t2x, s2y = ny + t2y, s2z = nz + t2z;
    const int dx = nx + t1x + t2x, dy = ny + t1y + t2y, dz = nz + t1z + t2z;

    const bool o1 = is_opaque(cache, s1x, s1y, s1z);
    const bool o2 = is_opaque(cache, s2x, s2y, s2z);
    const bool od = is_opaque(cache, dx, dy, dz);

    // Classic vertex AO curve: 0 (darkest) .. 3 (unoccluded)
    constexpr std::array<float, 4> ao_curve{{0.50F, 0.67F, 0.83F, 1.00F}};
    const int ao_level = (o1 && o2) ? 0 : (3 - (o1 ? 1 : 0) - (o2 ? 1 : 0) - (od ? 1 : 0));
    const float ao_factor = ao_curve[static_cast<std::size_t>(ao_level)];

    // Smooth light average across center + side1 + side2 + diagonal.
    // Opaque neighbors fall back to center light so walls do not bleed false zero-light.
    const float bl1 = static_cast<float>(o1 ? c_bl : cache.get_block_light(s1x, s1y, s1z));
    const float bl2 = static_cast<float>(o2 ? c_bl : cache.get_block_light(s2x, s2y, s2z));
    const float bld = static_cast<float>(od ? c_bl : cache.get_block_light(dx, dy, dz));
    const float avg_bl = (static_cast<float>(c_bl) + bl1 + bl2 + bld) * 0.25F;

    const float sl1 = static_cast<float>(o1 ? c_sl : cache.get_sky_light(s1x, s1y, s1z));
    const float sl2 = static_cast<float>(o2 ? c_sl : cache.get_sky_light(s2x, s2y, s2z));
    const float sld = static_cast<float>(od ? c_sl : cache.get_sky_light(dx, dy, dz));
    const float avg_sl = (static_cast<float>(c_sl) + sl1 + sl2 + sld) * 0.25F;

    return corner_light{
        static_cast<std::uint8_t>(std::clamp(std::lround(avg_bl), 0L, 15L)),
        static_cast<std::uint8_t>(std::clamp(std::lround(avg_sl), 0L, 15L)),
        ao_factor,
        compute_final_shade(f.shade, avg_bl, avg_sl, ao_factor)};
}

void append_quad(chunk_mesh& mesh,
                 const section_neighbor_cache& cache,
                 int lx, int ly, int lz,
                 float bx, float by, float bz,
                 const face_desc& f,
                 std::uint8_t tile_idx,
                 bool smooth_lighting,
                 std::uint8_t tr = 255U,
                 std::uint8_t tg = 255U,
                 std::uint8_t tb = 255U,
                 std::uint8_t ta = 255U) {
    constexpr float tile_step = 1.0F / 16.0F;
    const auto col = static_cast<float>(tile_idx % 16U);
    const auto row = static_cast<float>(tile_idx / 16U);
    const float u0 = col * tile_step;
    const float v0 = row * tile_step;
    const float u1 = u0 + tile_step;
    const float v1 = v0 + tile_step;

    const std::array<std::array<float, 2>, 4> uvs{{
        {u0, v1},
        {u1, v1},
        {u1, v0},
        {u0, v0},
    }};

    std::array<corner_light, 4> lights{};
    const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
    for (std::size_t i = 0; i < 4U; ++i) {
        lights[i] = sample_corner_light(cache, lx, ly, lz, f, f.corners[i], smooth_lighting);
        mesh.vertices.push_back(chunk_vertex{
            bx + f.corners[i][0],
            by + f.corners[i][1],
            bz + f.corners[i][2],
            uvs[i][0],
            uvs[i][1],
            lights[i].block_light,
            lights[i].sky_light,
            lights[i].shade,
            tr, tg, tb, ta});
    }

    // Flip quad diagonal when needed to avoid AO shading anisotropy artifacts.
    const bool flip = smooth_lighting && ((lights[0].ao + lights[2].ao) < (lights[1].ao + lights[3].ao));
    if (flip) {
        mesh.indices.push_back(base + 1U);
        mesh.indices.push_back(base + 2U);
        mesh.indices.push_back(base + 3U);
        mesh.indices.push_back(base + 1U);
        mesh.indices.push_back(base + 3U);
        mesh.indices.push_back(base + 0U);
    } else {
        mesh.indices.push_back(base + 0U);
        mesh.indices.push_back(base + 1U);
        mesh.indices.push_back(base + 2U);
        mesh.indices.push_back(base + 0U);
        mesh.indices.push_back(base + 2U);
        mesh.indices.push_back(base + 3U);
    }
}

}  // namespace

std::uint8_t terrain_tile_index(std::uint16_t block_id, block_face face) noexcept {
    // Clean-room index mapping into the standard 16x16 vanilla MC 1.2.5 terrain atlas
    switch (block_id) {
        case 1:  return 1U;    // stone
        case 2:                // grass
            if (face == block_face::pos_y) return 0U;
            if (face == block_face::neg_y) return 2U;
            return 3U;
        case 3:  return 2U;    // dirt
        case 4:  return 16U;   // cobblestone
        case 5:  return 4U;    // planks
        case 7:  return 17U;   // bedrock
        case 8:  return 205U;  // flowing_water
        case 9:  return 205U;  // water
        case 10: return 237U;  // flowing_lava
        case 11: return 237U;  // lava
        case 12: return 18U;   // sand
        case 13: return 19U;   // gravel
        case 14: return 32U;   // gold_ore
        case 15: return 33U;   // iron_ore
        case 16: return 34U;   // coal_ore
        case 17:               // log
            return (face == block_face::pos_y || face == block_face::neg_y) ? 21U : 20U;
        case 18: return 52U;   // leaves
        case 20: return 49U;   // glass
        case 21: return 160U;  // lapis_ore
        case 22: return 144U;  // lapis_block
        case 23:               // dispenser
            if (face == block_face::pos_y || face == block_face::neg_y) return 62U;
            return (face == block_face::pos_z) ? 46U : 45U;
        case 25: return 74U;   // note_block
        case 29:               // sticky_piston
            return (face == block_face::pos_y) ? 106U : (face == block_face::neg_y ? 109U : 108U);
        case 30: return 11U;   // web
        case 33:               // piston
            return (face == block_face::pos_y) ? 107U : (face == block_face::neg_y ? 109U : 108U);
        case 26:               // bed
            if (face == block_face::pos_y) return 134U;
            if (face == block_face::neg_y) return 4U;
            return 150U;
        case 27: return 163U;  // golden_rail (powered rail)
        case 28: return 195U;  // detector_rail
        case 55: return 165U;  // redstone_wire
        case 66: return 128U;  // rail
        case 24:               // sandstone
            if (face == block_face::pos_y) return 176U;
            if (face == block_face::neg_y) return 208U;
            return 192U;
        case 6:  return 15U;   // sapling
        case 31: return 39U;   // tallgrass
        case 32: return 55U;   // dead_bush
        case 37: return 13U;   // yellow_flower
        case 38: return 12U;   // red_rose
        case 39: return 29U;   // brown_mushroom
        case 40: return 28U;   // red_mushroom
        case 59: return 88U;   // crops
        case 35: return 64U;   // wool
        case 41: return 23U;   // gold_block
        case 42: return 22U;   // iron_block
        case 43: return (face == block_face::pos_y || face == block_face::neg_y) ? 6U : 5U;
        case 44: return (face == block_face::pos_y || face == block_face::neg_y) ? 6U : 5U;
        case 45: return 7U;    // brick_block
        case 46:               // tnt
            if (face == block_face::pos_y) return 9U;
            if (face == block_face::neg_y) return 10U;
            return 8U;
        case 47:               // bookshelf
            return (face == block_face::pos_y || face == block_face::neg_y) ? 4U : 35U;
        case 48: return 36U;   // mossy_cobblestone
        case 49: return 37U;   // obsidian
        case 50: return 80U;   // torch
        case 52: return 65U;   // mob_spawner
        case 53: return 4U;    // oak_stairs
        case 54:               // chest
            if (face == block_face::pos_y || face == block_face::neg_y) return 25U;
            return (face == block_face::pos_z) ? 27U : 26U;
        case 56: return 50U;   // diamond_ore
        case 57: return 24U;   // diamond_block
        case 58:               // crafting_table
            if (face == block_face::pos_y) return 43U;
            if (face == block_face::neg_y) return 4U;
            return (face == block_face::pos_z || face == block_face::neg_x) ? 59U : 60U;
        case 60: return (face == block_face::pos_y) ? 87U : 2U;  // farmland
        case 61:               // furnace
            if (face == block_face::pos_y || face == block_face::neg_y) return 62U;
            return (face == block_face::pos_z) ? 44U : 45U;
        case 62:               // lit_furnace
            if (face == block_face::pos_y || face == block_face::neg_y) return 62U;
            return (face == block_face::pos_z) ? 61U : 45U;
        case 67: return 16U;   // cobblestone_stairs
        case 73: return 51U;   // redstone_ore
        case 74: return 51U;   // lit_redstone_ore
        case 78: return 66U;   // snow_layer
        case 79: return 67U;   // ice
        case 80: return 66U;   // snow
        case 81:               // cactus
            if (face == block_face::pos_y) return 69U;
            if (face == block_face::neg_y) return 71U;
            return 70U;
        case 82: return 72U;   // clay
        case 83: return 73U;   // sugar_cane
        case 84: return (face == block_face::pos_y) ? 75U : 74U;  // jukebox
        case 85: return 4U;    // fence
        case 86:               // pumpkin
            if (face == block_face::pos_y || face == block_face::neg_y) return 102U;
            return (face == block_face::pos_z) ? 119U : 118U;
        case 87: return 103U;  // netherrack
        case 88: return 104U;  // soul_sand
        case 89: return 105U;  // glowstone
        case 91:               // lit_pumpkin
            if (face == block_face::pos_y || face == block_face::neg_y) return 102U;
            return (face == block_face::pos_z) ? 120U : 118U;
        case 93: return 131U;  // repeater_off
        case 94: return 147U;  // repeater_on
        case 96: return 84U;   // trapdoor
        case 92:               // cake
            if (face == block_face::pos_y) return 121U;
            return (face == block_face::neg_y) ? 124U : 122U;
        case 98: return 54U;   // stonebrick
        case 101: return 85U;  // iron_bars
        case 102: return 49U;  // glass_pane
        case 103:              // melon_block
            return (face == block_face::pos_y || face == block_face::neg_y) ? 137U : 136U;
        case 106: return 143U; // vine
        case 107: return 4U;   // fence_gate
        case 108: return 7U;   // brick_stairs
        case 109: return 54U;  // stone_brick_stairs
        case 110:              // mycelium
            if (face == block_face::pos_y) return 78U;
            return (face == block_face::neg_y) ? 2U : 77U;
        case 111: return 76U;  // lily_pad
        case 112: return 224U; // nether_brick
        case 113: return 224U; // nether_brick_fence
        case 114: return 224U; // nether_brick_stairs
        case 116:              // enchantment_table
            if (face == block_face::pos_y) return 166U;
            return (face == block_face::neg_y) ? 183U : 182U;
        case 117: return 157U; // brewing_stand
        case 118: return 154U; // cauldron
        case 121: return 175U; // end_stone
        case 123: return 211U; // redstone_lamp_off
        case 124: return 212U; // redstone_lamp_on
        default: return 1U;
    }
}

chunk_mesh build_chunk_mesh(
    const world::world_cache& world,
    std::int32_t chunk_x,
    std::int32_t chunk_z,
    const mesh_options& options) {
    chunk_mesh mesh;
    const auto* col = world.find_chunk(chunk_x, chunk_z);
    if (!col) {
        return mesh;
    }

    std::unique_ptr<section_neighbor_cache> cache;

    for (std::size_t s = 0; s < world::chunk_section_count; ++s) {
        if (!col->sections[s].has_value()) {
            continue;
        }
        const int base_y = static_cast<int>(s) * 16;
        if (!cache) {
            cache = std::make_unique<section_neighbor_cache>();
        }
        fill_section_cache(*cache, world, chunk_x, chunk_z, col, base_y);
        for (int ly = 0; ly < 16; ++ly) {
            const int wy = base_y + ly;
            for (int lz = 0; lz < 16; ++lz) {
                for (int lx = 0; lx < 16; ++lx) {
                    const std::uint16_t id = cache->get_block_id(lx, ly, lz);
                    if (id == 0U) continue;
                    const auto& info = registries::get_block_info(id);
                    const bool is_slab = (id == 44U);
                    const bool is_torch = (id == 50U || id == 75U || id == 76U);
                    const bool is_fluid = (id == 8U || id == 9U || id == 10U || id == 11U);
                    const bool is_fence = (id == 85U || id == 113U);
                    const bool is_door = (id == 64U || id == 71U);
                    const bool is_trapdoor = (id == 96U);
                    const bool is_repeater = (id == 93U || id == 94U);
                    const bool is_vine = (id == 106U);
                    const bool is_lily = (id == 111U);
                    const bool is_stairs = (id == 53U || id == 67U);
                    const bool is_sign = (id == 63U || id == 68U);
                    const bool is_bed = (id == 26U);
                    const bool is_rail = (id == 27U || id == 28U || id == 66U);
                    const bool is_wire = (id == 55U);
                    const bool is_cross_plant =
                        (id == 6U || id == 31U || id == 32U || id == 37U ||
                         id == 38U || id == 39U || id == 40U || id == 59U || id == 83U);
                    if (is_cross_plant) {
                        const std::uint8_t tile = terrain_tile_index(id, block_face::pos_z);
                        constexpr float step = 1.0F / 16.0F;
                        const float u0 = static_cast<float>(tile % 16U) * step;
                        const float v0 = static_cast<float>(tile / 16U) * step;
                        const float u1 = u0 + step;
                        const float v1 = v0 + step;
                        const std::uint8_t bl = cache->get_block_light(lx, ly, lz);
                        const std::uint8_t sl = cache->get_sky_light(lx, ly, lz);
                        const std::uint8_t sh = compute_final_shade(230U, static_cast<float>(bl), static_cast<float>(sl), 1.0F);
                        const std::uint8_t tr = (id == 31U) ? 140U : 255U;
                        const std::uint8_t tg = (id == 31U) ? 200U : 255U;
                        const std::uint8_t tb = (id == 31U) ? 90U  : 255U;
                        const float px0 = static_cast<float>(lx) + 0.1F;
                        const float px1 = static_cast<float>(lx) + 0.9F;
                        const float py0 = static_cast<float>(wy);
                        const float py1 = static_cast<float>(wy) + 0.85F;
                        const float pz0 = static_cast<float>(lz) + 0.1F;
                        const float pz1 = static_cast<float>(lz) + 0.9F;
                        auto emit_diag = [&](float ax, float az, float bx, float bz) {
                            const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
                            mesh.vertices.push_back(chunk_vertex{ax, py0, az, u0, v1, bl, sl, sh, tr, tg, tb, 255U});
                            mesh.vertices.push_back(chunk_vertex{bx, py0, bz, u1, v1, bl, sl, sh, tr, tg, tb, 255U});
                            mesh.vertices.push_back(chunk_vertex{bx, py1, bz, u1, v0, bl, sl, sh, tr, tg, tb, 255U});
                            mesh.vertices.push_back(chunk_vertex{ax, py1, az, u0, v0, bl, sl, sh, tr, tg, tb, 255U});
                            mesh.indices.push_back(base + 0U);
                            mesh.indices.push_back(base + 1U);
                            mesh.indices.push_back(base + 2U);
                            mesh.indices.push_back(base + 0U);
                            mesh.indices.push_back(base + 2U);
                            mesh.indices.push_back(base + 3U);
                        };
                        emit_diag(px0, pz0, px1, pz1);
                        emit_diag(px0, pz1, px1, pz0);
                        continue;
                    }
                    if (is_rail || is_wire || is_lily) {
                        const std::uint8_t tile = terrain_tile_index(id, block_face::pos_y);
                        constexpr float step = 1.0F / 16.0F;
                        const float u0 = static_cast<float>(tile % 16U) * step;
                        const float v0 = static_cast<float>(tile / 16U) * step;
                        const float u1 = u0 + step;
                        const float v1 = v0 + step;
                        const std::uint8_t bl = cache->get_block_light(lx, ly, lz);
                        const std::uint8_t sl = cache->get_sky_light(lx, ly, lz);
                        const std::uint8_t sh = compute_final_shade(255U, static_cast<float>(bl), static_cast<float>(sl), 1.0F);
                        std::uint8_t cr = 255U, cg = 255U, cb = 255U;
                        if (is_wire) {
                            const std::uint8_t pwr = col->get_metadata(lx, wy, lz) & 0x0FU;
                            cr = static_cast<std::uint8_t>(76U + pwr * 11U);
                            cg = static_cast<std::uint8_t>(pwr > 0U ? (10U + pwr * 2U) : 0U);
                            cb = 0U;
                        }
                        const float py = static_cast<float>(wy) + (is_rail ? 0.0625F : 0.015625F);
                        const float px0 = static_cast<float>(lx);
                        const float px1 = px0 + 1.0F;
                        const float pz0 = static_cast<float>(lz);
                        const float pz1 = pz0 + 1.0F;
                        const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
                        mesh.vertices.push_back(chunk_vertex{px0, py, pz1, u0, v1, bl, sl, sh, cr, cg, cb, 255U});
                        mesh.vertices.push_back(chunk_vertex{px1, py, pz1, u1, v1, bl, sl, sh, cr, cg, cb, 255U});
                        mesh.vertices.push_back(chunk_vertex{px1, py, pz0, u1, v0, bl, sl, sh, cr, cg, cb, 255U});
                        mesh.vertices.push_back(chunk_vertex{px0, py, pz0, u0, v0, bl, sl, sh, cr, cg, cb, 255U});
                        mesh.indices.push_back(base + 0U);
                        mesh.indices.push_back(base + 1U);
                        mesh.indices.push_back(base + 2U);
                        mesh.indices.push_back(base + 0U);
                        mesh.indices.push_back(base + 2U);
                        mesh.indices.push_back(base + 3U);
                        continue;
                    }
                    if (info.shape != registries::block_render_shape::full_cube &&
                        !is_slab && !is_torch && !is_fluid && !is_fence && !is_door && !is_trapdoor && !is_repeater && !is_vine && !is_stairs && !is_sign && !is_bed) {
                        continue;
                    }
                    if (is_slab || is_torch || is_fluid || is_fence || is_door || is_trapdoor || is_repeater || is_vine || is_stairs || is_sign || is_bed) {
                        float fluid_h = 0.875F;
                        if (is_fluid) {
                            const std::uint8_t meta = col->get_metadata(lx, wy, lz);
                            if ((meta & 0x08U) != 0U) {
                                fluid_h = 1.0F;
                            } else {
                                const int lvl = static_cast<int>(meta & 0x07U);
                                fluid_h = (lvl == 0) ? 0.875F : (static_cast<float>(8 - lvl) / 9.0F);
                            }
                        }
                        const std::uint8_t meta = col->get_metadata(lx, wy, lz);
                        float ox0 = is_torch ? 0.4375F : (is_fence ? 0.375F : (is_sign ? 0.0625F : 0.0F));
                        float ox1 = is_torch ? 0.5625F : (is_fence ? 0.625F : (is_sign ? 0.9375F : 1.0F));
                        float oy0 = is_sign ? 0.25F : (is_bed ? 0.1875F : 0.0F);
                        float oy1 = is_slab ? 0.5F : (is_torch ? 0.625F : (is_fluid ? fluid_h : (is_stairs ? 0.5F : (is_sign ? 0.875F : (is_bed ? 0.5625F : 1.0F)))));
                        float oz0 = is_torch ? 0.4375F : (is_fence ? 0.375F : (is_sign ? 0.4375F : 0.0F));
                        float oz1 = is_torch ? 0.5625F : (is_fence ? 0.625F : (is_door ? 0.1875F : (is_sign ? 0.5625F : 1.0F)));
                        if (is_torch) {
                            const std::uint8_t dir = static_cast<std::uint8_t>(meta & 0x07U);
                            if (dir == 1U) { ox0 = 0.0F; ox1 = 0.1875F; oy0 = 0.2F; oy1 = 0.8F; }
                            else if (dir == 2U) { ox0 = 0.8125F; ox1 = 1.0F; oy0 = 0.2F; oy1 = 0.8F; }
                            else if (dir == 3U) { oz0 = 0.0F; oz1 = 0.1875F; oy0 = 0.2F; oy1 = 0.8F; }
                            else if (dir == 4U) { oz0 = 0.8125F; oz1 = 1.0F; oy0 = 0.2F; oy1 = 0.8F; }
                        } else if (is_door) {
                            const bool open = (meta & 0x04U) != 0U;
                            const std::uint8_t facing = static_cast<std::uint8_t>(meta & 0x03U);
                            constexpr float t = 0.1875F;
                            ox0 = 0.0F; ox1 = 1.0F; oz0 = 0.0F; oz1 = 1.0F;
                            if (!open) {
                                if (facing == 0U) oz1 = t;
                                else if (facing == 1U) ox0 = 1.0F - t;
                                else if (facing == 2U) oz0 = 1.0F - t;
                                else ox1 = t;
                            } else {
                                if (facing == 0U) ox1 = t;
                                else if (facing == 1U) oz1 = t;
                                else if (facing == 2U) ox0 = 1.0F - t;
                                else oz0 = 1.0F - t;
                            }
                        } else if (is_trapdoor) {
                            const bool open = (meta & 0x04U) != 0U;
                            const bool top = (meta & 0x08U) != 0U;
                            const std::uint8_t facing = static_cast<std::uint8_t>(meta & 0x03U);
                            constexpr float t = 0.1875F;
                            if (!open) {
                                oy0 = top ? (1.0F - t) : 0.0F;
                                oy1 = top ? 1.0F : t;
                            } else if (facing == 0U) {
                                oz0 = 1.0F - t;
                            } else if (facing == 1U) {
                                oz1 = t;
                            } else if (facing == 2U) {
                                ox0 = 1.0F - t;
                            } else {
                                ox1 = t;
                            }
                        } else if (is_repeater) {
                            oy0 = 0.0F;
                            oy1 = 0.125F;
                        } else if (is_vine) {
                            constexpr float t = 0.0625F;
                            if ((meta & 0x01U) != 0U) oz0 = 1.0F - t;
                            else if ((meta & 0x04U) != 0U) oz1 = t;
                            else if ((meta & 0x02U) != 0U) ox1 = t;
                            else if ((meta & 0x08U) != 0U) ox0 = 1.0F - t;
                            else oz0 = 1.0F - t;
                        } else if (is_stairs && (meta & 0x04U) != 0U) {
                            oy0 = 0.5F;
                            oy1 = 1.0F;
                        }
                        const float x0 = static_cast<float>(lx) + ox0;
                        const float x1 = static_cast<float>(lx) + ox1;
                        const float y0 = static_cast<float>(wy) + oy0;
                        const float y1 = static_cast<float>(wy) + oy1;
                        const float z0 = static_cast<float>(lz) + oz0;
                        const float z1 = static_cast<float>(lz) + oz1;
                        const std::uint8_t tile = terrain_tile_index(id, block_face::pos_y);
                        const float u0 = static_cast<float>(tile % 16U) / 16.0F;
                        const float v0 = static_cast<float>(tile / 16U) / 16.0F;
                        const float u1 = u0 + 1.0F / 16.0F;
                        const float v1 = v0 + 1.0F / 16.0F;
                        const std::uint8_t bl = cache->get_block_light(lx, ly, lz);
                        const std::uint8_t sl = cache->get_sky_light(lx, ly, lz);
                        for (const auto& f : all_faces) {
                            if (is_fluid) {
                                const auto nid = cache->get_block_id(lx + f.dx, ly + f.dy, lz + f.dz);
                                if (nid == 8U || nid == 9U || nid == 10U || nid == 11U) continue;
                                if (registries::get_block_info(nid).opaque) continue;
                            }
                            const std::uint32_t base = static_cast<std::uint32_t>(mesh.vertices.size());
                            for (int vi = 0; vi < 4; ++vi) {
                                const auto& c = f.corners[static_cast<std::size_t>(vi)];
                                const float px = (c[0] == 0) ? x0 : x1;
                                float py = (c[1] == 0) ? y0 : y1;
                                const std::uint8_t self_meta = is_fluid ? col->get_metadata(lx, wy, lz) : 0U;
                                if (is_fluid && c[1] != 0 && (self_meta & 0x08U) == 0U && (self_meta & 0x07U) != 0U) {
                                    const int ox = (c[0] == 0) ? -1 : 1;
                                    const int oz = (c[2] == 0) ? -1 : 1;
                                    float h_sum = fluid_h;
                                    int h_cnt = 1;
                                    auto sample_f = [&](int dx, int dz) {
                                        const int nx = lx + dx;
                                        const int nz = lz + dz;
                                        if (nx < 0 || nx >= 16 || nz < 0 || nz >= 16) return;
                                        const auto nid = col->get_block_id(nx, wy, nz);
                                        if (nid == id) {
                                            const std::uint8_t nmeta = col->get_metadata(nx, wy, nz);
                                            const float nh = ((nmeta & 0x08U) != 0U) ? 1.0F
                                                : ((nmeta & 0x07U) == 0U ? 0.875F
                                                   : (static_cast<float>(8 - static_cast<int>(nmeta & 0x07U)) / 9.0F));
                                            h_sum += nh;
                                            ++h_cnt;
                                        } else if (nid == 0U) {
                                            h_sum += 0.125F;
                                            ++h_cnt;
                                        }
                                    };
                                    sample_f(ox, 0);
                                    sample_f(0, oz);
                                    py = static_cast<float>(wy) + (h_sum / static_cast<float>(h_cnt));
                                }
                                const float pz = (c[2] == 0) ? z0 : z1;
                                const float u = (vi == 1 || vi == 2) ? u1 : u0;
                                const float v = (vi == 2 || vi == 3) ? v0 : v1;
                                mesh.vertices.push_back(chunk_vertex{px, py, pz, u, v, bl, sl, f.shade});
                            }
                            mesh.indices.push_back(base + 0U);
                            mesh.indices.push_back(base + 1U);
                            mesh.indices.push_back(base + 2U);
                            mesh.indices.push_back(base + 0U);
                            mesh.indices.push_back(base + 2U);
                            mesh.indices.push_back(base + 3U);
                        }
                        if (is_fence) {
                            auto emit_box = [&](float bx0, float by0, float bz0, float bx1, float by1, float bz1) {
                                for (const auto& f : all_faces) {
                                    const std::uint32_t base = static_cast<std::uint32_t>(mesh.vertices.size());
                                    for (int vi = 0; vi < 4; ++vi) {
                                        const auto& c = f.corners[static_cast<std::size_t>(vi)];
                                        const float px = (c[0] == 0) ? bx0 : bx1;
                                        const float py = (c[1] == 0) ? by0 : by1;
                                        const float pz = (c[2] == 0) ? bz0 : bz1;
                                        const float u = (vi == 1 || vi == 2) ? u1 : u0;
                                        const float v = (vi == 2 || vi == 3) ? v0 : v1;
                                        mesh.vertices.push_back(chunk_vertex{px, py, pz, u, v, bl, sl, f.shade});
                                    }
                                    mesh.indices.push_back(base + 0U);
                                    mesh.indices.push_back(base + 1U);
                                    mesh.indices.push_back(base + 2U);
                                    mesh.indices.push_back(base + 0U);
                                    mesh.indices.push_back(base + 2U);
                                    mesh.indices.push_back(base + 3U);
                                }
                            };
                            auto fence_connects = [&](int dx, int dz) noexcept -> bool {
                                const auto nid = cache->get_block_id(lx + dx, ly, lz + dz);
                                return nid == id || registries::get_block_info(nid).opaque;
                            };
                            const float fx = static_cast<float>(lx);
                            const float fy = static_cast<float>(wy);
                            const float fz = static_cast<float>(lz);
                            if (fence_connects(-1, 0)) {
                                emit_box(fx, fy + 0.375F, fz + 0.4375F, fx + 0.375F, fy + 0.5625F, fz + 0.5625F);
                                emit_box(fx, fy + 0.75F,  fz + 0.4375F, fx + 0.375F, fy + 0.9375F, fz + 0.5625F);
                            }
                            if (fence_connects(1, 0)) {
                                emit_box(fx + 0.625F, fy + 0.375F, fz + 0.4375F, fx + 1.0F, fy + 0.5625F, fz + 0.5625F);
                                emit_box(fx + 0.625F, fy + 0.75F,  fz + 0.4375F, fx + 1.0F, fy + 0.9375F, fz + 0.5625F);
                            }
                            if (fence_connects(0, -1)) {
                                emit_box(fx + 0.4375F, fy + 0.375F, fz, fx + 0.5625F, fy + 0.5625F, fz + 0.375F);
                                emit_box(fx + 0.4375F, fy + 0.75F,  fz, fx + 0.5625F, fy + 0.9375F, fz + 0.375F);
                            }
                            if (fence_connects(0, 1)) {
                                emit_box(fx + 0.4375F, fy + 0.375F, fz + 0.625F, fx + 0.5625F, fy + 0.5625F, fz + 1.0F);
                                emit_box(fx + 0.4375F, fy + 0.75F,  fz + 0.625F, fx + 0.5625F, fy + 0.9375F, fz + 1.0F);
                            }
                        }
                        if (is_stairs) {
                            const bool inverted = (meta & 0x04U) != 0U;
                            const std::uint8_t sdir = static_cast<std::uint8_t>(meta & 0x03U);
                            float lx0 = 0.0F, lx1 = 1.0F, lz0 = 0.0F, lz1 = 1.0F;
                            if (sdir == 0U) lx0 = 0.5F;
                            else if (sdir == 1U) lx1 = 0.5F;
                            else if (sdir == 2U) lz0 = 0.5F;
                            else lz1 = 0.5F;
                            const float sx0 = static_cast<float>(lx) + lx0;
                            const float sx1 = static_cast<float>(lx) + lx1;
                            const float sy0 = static_cast<float>(wy) + (inverted ? 0.0F : 0.5F);
                            const float sy1 = static_cast<float>(wy) + (inverted ? 0.5F : 1.0F);
                            const float sz0 = static_cast<float>(lz) + lz0;
                            const float sz1 = static_cast<float>(lz) + lz1;
                            for (const auto& f : all_faces) {
                                const std::uint32_t base = static_cast<std::uint32_t>(mesh.vertices.size());
                                for (int vi = 0; vi < 4; ++vi) {
                                    const auto& c = f.corners[static_cast<std::size_t>(vi)];
                                    const float px = (c[0] == 0) ? sx0 : sx1;
                                    const float py = (c[1] == 0) ? sy0 : sy1;
                                    const float pz = (c[2] == 0) ? sz0 : sz1;
                                    const float u = (vi == 1 || vi == 2) ? u1 : u0;
                                    const float v = (vi == 2 || vi == 3) ? v0 : v1;
                                    mesh.vertices.push_back(chunk_vertex{px, py, pz, u, v, bl, sl, f.shade});
                                }
                                mesh.indices.push_back(base + 0U);
                                mesh.indices.push_back(base + 1U);
                                mesh.indices.push_back(base + 2U);
                                mesh.indices.push_back(base + 0U);
                                mesh.indices.push_back(base + 2U);
                                mesh.indices.push_back(base + 3U);
                            }
                        }
                        continue;
                    }

                    for (const auto& f : all_faces) {
                        const std::uint16_t neighbor_id =
                            cache->get_block_id(lx + f.dx, ly + f.dy, lz + f.dz);
                        const auto& ninfo = registries::get_block_info(neighbor_id);
                        if (ninfo.opaque) {
                            continue;
                        }
                        std::uint8_t tr = 255U, tg = 255U, tb = 255U;
                        if ((id == 2U && f.face == block_face::pos_y) || id == 18U) {
                            const auto bt = biome_tint_for_id(col->biomes[static_cast<std::size_t>(lz * 16 + lx)]);
                            tr = static_cast<std::uint8_t>(std::clamp(std::lround(bt.r * 255.0F), 0L, 255L));
                            tg = static_cast<std::uint8_t>(std::clamp(std::lround(bt.g * 255.0F), 0L, 255L));
                            tb = static_cast<std::uint8_t>(std::clamp(std::lround(bt.b * 255.0F), 0L, 255L));
                        }
                        append_quad(
                            mesh,
                            *cache,
                            lx, ly, lz,
                            static_cast<float>(lx),
                            static_cast<float>(wy),
                            static_cast<float>(lz),
                            f,
                            [&]() noexcept -> std::uint8_t {
                                if (id == 61U || id == 62U || id == 54U) {
                                    const std::uint8_t fmeta = static_cast<std::uint8_t>(col->get_metadata(lx, wy, lz) & 0x07U);
                                    block_face front = block_face::pos_z;
                                    if (fmeta == 2U) front = block_face::neg_z;
                                    else if (fmeta == 4U) front = block_face::neg_x;
                                    else if (fmeta == 5U) front = block_face::pos_x;
                                    if (id == 54U) {
                                        if (f.face == block_face::pos_y || f.face == block_face::neg_y) return 25U;
                                        return (f.face == front) ? 27U : 26U;
                                    }
                                    if (f.face == block_face::pos_y || f.face == block_face::neg_y) return 62U;
                                    if (f.face == front) return (id == 62U) ? 61U : 44U;
                                    return 45U;
                                }
                                return terrain_tile_index(id, f.face);
                            }(),
                            options.smooth_lighting,
                            tr, tg, tb, 255U);
                    }
                }
            }
        }
    }

    return mesh;
}

chunk_mesh build_chunk_mesh(
    const world::world_cache& world,
    std::int32_t chunk_x,
    std::int32_t chunk_z) {
    return build_chunk_mesh(world, chunk_x, chunk_z, mesh_options{});
}


biome_tint biome_tint_for_id(std::uint8_t biome_id) noexcept {
    switch (biome_id) {
        case 0U:   // ocean
            return {0.55F, 0.70F, 0.42F};
        case 1U:   // plains
            return {0.57F, 0.74F, 0.35F};
        case 2U:   // desert
        case 17U:  // desert_hills
            return {0.75F, 0.72F, 0.42F};
        case 3U:   // extreme_hills
        case 20U:  // extreme_hills_edge
            return {0.54F, 0.69F, 0.44F};
        case 4U:   // forest
        case 18U:  // forest_hills
            return {0.48F, 0.72F, 0.32F};
        case 5U:   // taiga
        case 19U:  // taiga_hills
            return {0.52F, 0.65F, 0.48F};
        case 6U:   // swampland
            return {0.42F, 0.44F, 0.22F};
        case 7U:   // river
            return {0.55F, 0.72F, 0.40F};
        case 8U:   // hell
            return {0.75F, 0.72F, 0.42F};
        case 9U:   // sky
            return {0.55F, 0.73F, 0.36F};
        case 10U:  // frozen_ocean
        case 11U:  // frozen_river
        case 12U:  // ice_plains
        case 13U:  // ice_mountains
            return {0.50F, 0.64F, 0.50F};
        case 14U:  // mushroom_island
        case 15U:  // mushroom_island_shore
            return {0.33F, 0.78F, 0.24F};
        case 16U:  // beach
            return {0.57F, 0.74F, 0.35F};
        case 21U:  // jungle
        case 22U:  // jungle_hills
            return {0.35F, 0.78F, 0.20F};
        default:
            return {0.55F, 0.73F, 0.36F};
    }
}


bool is_translucent_block(std::uint16_t block_id) noexcept {
    return block_id == 8U || block_id == 9U || block_id == 20U || block_id == 79U;
}

chunk_mesh build_chunk_translucent_mesh(
    const world::world_cache& world,
    std::int32_t chunk_x,
    std::int32_t chunk_z,
    const mesh_options& options) {
    chunk_mesh mesh;
    const auto* col = world.find_chunk(chunk_x, chunk_z);
    if (col == nullptr) {
        return mesh;
    }

    std::unique_ptr<section_neighbor_cache> cache;

    for (std::size_t s = 0; s < world::chunk_section_count; ++s) {
        if (!col->sections[s].has_value()) {
            continue;
        }
        const int base_y = static_cast<int>(s) * 16;
        if (!cache) {
            cache = std::make_unique<section_neighbor_cache>();
        }
        fill_section_cache(*cache, world, chunk_x, chunk_z, col, base_y);
        for (int ly = 0; ly < 16; ++ly) {
            const int wy = base_y + ly;
            for (int lz = 0; lz < 16; ++lz) {
                for (int lx = 0; lx < 16; ++lx) {
                    const std::uint16_t id = cache->get_block_id(lx, ly, lz);
                    if (!is_translucent_block(id)) {
                        continue;
                    }
                    const bool is_water = (id == 8U || id == 9U);
                    const bool is_ice = (id == 79U);
                    const std::uint8_t tr = is_water ? 64U : (is_ice ? 160U : 255U);
                    const std::uint8_t tg = is_water ? 118U : (is_ice ? 200U : 255U);
                    const std::uint8_t tb = is_water ? 230U : 255U;
                    const std::uint8_t ta = is_water ? 178U : (is_ice ? 190U : 220U);

                    for (const auto& f : all_faces) {
                        const std::uint16_t nid =
                            cache->get_block_id(lx + f.dx, ly + f.dy, lz + f.dz);
                        if (nid == id || registries::get_block_info(nid).opaque) {
                            continue;
                        }
                        if (is_water && (nid == 8U || nid == 9U)) {
                            continue;
                        }
                        append_quad(
                            mesh,
                            *cache,
                            lx, ly, lz,
                            static_cast<float>(lx),
                            static_cast<float>(wy),
                            static_cast<float>(lz),
                            f,
                            terrain_tile_index(id, f.face),
                            options.smooth_lighting,
                            tr, tg, tb, ta);
                    }
                }
            }
        }
    }
    return mesh;
}

void sort_translucent_mesh_back_to_front(
    chunk_mesh& mesh,
    float local_cam_x,
    float local_cam_y,
    float local_cam_z) {
    const std::size_t qcount = mesh.indices.size() / 6U;
    if (qcount <= 1U) {
        return;
    }
    struct quad_entry {
        std::array<std::uint32_t, 6> idx{};
        float dist_sq{0.0F};
    };
    std::vector<quad_entry> quads;
    quads.reserve(qcount);
    for (std::size_t q = 0U; q < qcount; ++q) {
        quad_entry e;
        float cx = 0.0F;
        float cy = 0.0F;
        float cz = 0.0F;
        for (std::size_t k = 0U; k < 6U; ++k) {
            const std::uint32_t vi = mesh.indices[q * 6U + k];
            e.idx[k] = vi;
            if (vi < mesh.vertices.size()) {
                cx += mesh.vertices[vi].x;
                cy += mesh.vertices[vi].y;
                cz += mesh.vertices[vi].z;
            }
        }
        cx /= 6.0F;
        cy /= 6.0F;
        cz /= 6.0F;
        const float dx = cx - local_cam_x;
        const float dy = cy - local_cam_y;
        const float dz = cz - local_cam_z;
        e.dist_sq = dx * dx + dy * dy + dz * dz;
        quads.push_back(e);
    }
    std::sort(quads.begin(), quads.end(), [](const quad_entry& a, const quad_entry& b) noexcept {
        return a.dist_sq > b.dist_sq;
    });
    for (std::size_t q = 0U; q < qcount; ++q) {
        for (std::size_t k = 0U; k < 6U; ++k) {
            mesh.indices[q * 6U + k] = quads[q].idx[k];
        }
    }
}

}  // namespace mc125::render
