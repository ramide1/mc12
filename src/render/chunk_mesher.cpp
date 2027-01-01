#include "mc125/render/chunk_mesher.h"

#include "mc125/registries/blocks.h"

#include <algorithm>
#include <array>
#include <cmath>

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

bool is_opaque(const world::world_cache& world,
               std::int32_t wx, std::int32_t wy, std::int32_t wz) noexcept {
    return registries::get_block_info(world.get_block_id(wx, wy, wz)).opaque;
}

std::uint8_t compute_final_shade(std::uint8_t face_shade, float avg_block, float avg_sky,
                                 float ao) noexcept {
    const float effective = std::clamp(std::max(avg_block, avg_sky), 0.0F, 15.0F);
    const float light_factor = 0.05F + 0.95F * (effective / 15.0F);
    const float raw = static_cast<float>(face_shade) * light_factor * ao;
    return static_cast<std::uint8_t>(std::clamp(std::lround(raw), 0L, 255L));
}

corner_light sample_corner_light(const world::world_cache& world,
                                 std::int32_t wx, std::int32_t wy, std::int32_t wz,
                                 const face_desc& f,
                                 const std::array<float, 3>& corner,
                                 bool smooth_lighting) noexcept {
    const std::int32_t nx = wx + f.dx;
    const std::int32_t ny = wy + f.dy;
    const std::int32_t nz = wz + f.dz;

    const std::uint8_t c_bl = world.get_block_light(nx, ny, nz);
    const std::uint8_t c_sl = world.get_sky_light(nx, ny, nz);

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

    const std::int32_t s1x = nx + t1x, s1y = ny + t1y, s1z = nz + t1z;
    const std::int32_t s2x = nx + t2x, s2y = ny + t2y, s2z = nz + t2z;
    const std::int32_t dx = nx + t1x + t2x, dy = ny + t1y + t2y, dz = nz + t1z + t2z;

    const bool o1 = is_opaque(world, s1x, s1y, s1z);
    const bool o2 = is_opaque(world, s2x, s2y, s2z);
    const bool od = is_opaque(world, dx, dy, dz);

    // Classic vertex AO curve: 0 (darkest) .. 3 (unoccluded)
    constexpr std::array<float, 4> ao_curve{{0.50F, 0.67F, 0.83F, 1.00F}};
    const int ao_level = (o1 && o2) ? 0 : (3 - (o1 ? 1 : 0) - (o2 ? 1 : 0) - (od ? 1 : 0));
    const float ao_factor = ao_curve[static_cast<std::size_t>(ao_level)];

    // Smooth light average across center + side1 + side2 + diagonal.
    // Opaque neighbors fall back to center light so walls do not bleed false zero-light.
    const float bl1 = static_cast<float>(o1 ? c_bl : world.get_block_light(s1x, s1y, s1z));
    const float bl2 = static_cast<float>(o2 ? c_bl : world.get_block_light(s2x, s2y, s2z));
    const float bld = static_cast<float>(od ? c_bl : world.get_block_light(dx, dy, dz));
    const float avg_bl = (static_cast<float>(c_bl) + bl1 + bl2 + bld) * 0.25F;

    const float sl1 = static_cast<float>(o1 ? c_sl : world.get_sky_light(s1x, s1y, s1z));
    const float sl2 = static_cast<float>(o2 ? c_sl : world.get_sky_light(s2x, s2y, s2z));
    const float sld = static_cast<float>(od ? c_sl : world.get_sky_light(dx, dy, dz));
    const float avg_sl = (static_cast<float>(c_sl) + sl1 + sl2 + sld) * 0.25F;

    return corner_light{
        static_cast<std::uint8_t>(std::clamp(std::lround(avg_bl), 0L, 15L)),
        static_cast<std::uint8_t>(std::clamp(std::lround(avg_sl), 0L, 15L)),
        ao_factor,
        compute_final_shade(f.shade, avg_bl, avg_sl, ao_factor)};
}

void append_quad(chunk_mesh& mesh,
                 const world::world_cache& world,
                 std::int32_t wx, std::int32_t wy, std::int32_t wz,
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
        lights[i] = sample_corner_light(world, wx, wy, wz, f, f.corners[i], smooth_lighting);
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
        case 12: return 18U;   // sand
        case 13: return 19U;   // gravel
        case 14: return 32U;   // gold_ore
        case 15: return 33U;   // iron_ore
        case 16: return 34U;   // coal_ore
        case 17:               // log
            return (face == block_face::pos_y || face == block_face::neg_y) ? 21U : 20U;
        case 18: return 52U;   // leaves
        case 20: return 49U;   // glass
        case 24:               // sandstone
            if (face == block_face::pos_y) return 176U;
            if (face == block_face::neg_y) return 208U;
            return 192U;
        case 35: return 64U;   // wool
        case 45: return 7U;    // brick_block
        case 49: return 37U;   // obsidian
        case 56: return 50U;   // diamond_ore
        case 89: return 105U;  // glowstone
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

    const std::int32_t world_ox = chunk_x * 16;
    const std::int32_t world_oz = chunk_z * 16;

    for (std::size_t s = 0; s < world::chunk_section_count; ++s) {
        if (!col->sections[s].has_value()) {
            continue;
        }
        const int base_y = static_cast<int>(s) * 16;
        for (int ly = 0; ly < 16; ++ly) {
            const int wy = base_y + ly;
            for (int lz = 0; lz < 16; ++lz) {
                for (int lx = 0; lx < 16; ++lx) {
                    const std::uint16_t id = col->get_block_id(lx, wy, lz);
                    if (id == 0U) continue;
                    const auto& info = registries::get_block_info(id);
                    const bool is_slab = (id == 44U);
                    const bool is_torch = (id == 50U || id == 75U || id == 76U);
                    const bool is_fluid = (id == 8U || id == 9U || id == 10U || id == 11U);
                    const bool is_fence = (id == 85U);
                    const bool is_door = (id == 64U || id == 71U);
                    const bool is_stairs = (id == 53U || id == 67U);
                    const bool is_sign = (id == 63U || id == 68U);
                    if (info.shape != registries::block_render_shape::full_cube &&
                        !is_slab && !is_torch && !is_fluid && !is_fence && !is_door && !is_stairs && !is_sign) {
                        continue;
                    }
                    if (is_slab || is_torch || is_fluid || is_fence || is_door || is_stairs || is_sign) {
                        const std::int32_t wx = world_ox + lx;
                        const std::int32_t wz = world_oz + lz;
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
                        const float x0 = static_cast<float>(lx) + (is_torch ? 0.4375F : (is_fence ? 0.375F : (is_sign ? 0.0625F : 0.0F)));
                        const float x1 = static_cast<float>(lx) + (is_torch ? 0.5625F : (is_fence ? 0.625F : (is_sign ? 0.9375F : 1.0F)));
                        const float y0 = static_cast<float>(wy) + (is_sign ? 0.25F : 0.0F);
                        const float y1 = static_cast<float>(wy) + (is_slab ? 0.5F : (is_torch ? 0.625F : (is_fluid ? fluid_h : (is_stairs ? 0.5F : (is_sign ? 0.875F : 1.0F)))));
                        const float z0 = static_cast<float>(lz) + (is_torch ? 0.4375F : (is_fence ? 0.375F : (is_sign ? 0.4375F : 0.0F)));
                        const float z1 = static_cast<float>(lz) + (is_torch ? 0.5625F : (is_fence ? 0.625F : (is_door ? 0.1875F : (is_sign ? 0.5625F : 1.0F))));
                        const std::uint8_t tile = terrain_tile_index(id, block_face::pos_y);
                        const float u0 = static_cast<float>(tile % 16U) / 16.0F;
                        const float v0 = static_cast<float>(tile / 16U) / 16.0F;
                        const float u1 = u0 + 1.0F / 16.0F;
                        const float v1 = v0 + 1.0F / 16.0F;
                        const std::uint8_t bl = world.get_block_light(wx, wy, wz);
                        const std::uint8_t sl = world.get_sky_light(wx, wy, wz);
                        for (const auto& f : all_faces) {
                            if (is_fluid) {
                                const auto nid = world.get_block_id(wx + f.dx, wy + f.dy, wz + f.dz);
                                if (nid == 8U || nid == 9U || nid == 10U || nid == 11U) continue;
                                if (registries::get_block_info(nid).opaque) continue;
                            }
                            const std::uint32_t base = static_cast<std::uint32_t>(mesh.vertices.size());
                            for (int vi = 0; vi < 4; ++vi) {
                                const auto& c = f.corners[static_cast<std::size_t>(vi)];
                                const float px = (c[0] == 0) ? x0 : x1;
                                const float py = (c[1] == 0) ? y0 : y1;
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
                        if (is_stairs) {
                            const float sx0 = static_cast<float>(lx);
                            const float sx1 = static_cast<float>(lx) + 1.0F;
                            const float sy0 = static_cast<float>(wy) + 0.5F;
                            const float sy1 = static_cast<float>(wy) + 1.0F;
                            const float sz0 = static_cast<float>(lz);
                            const float sz1 = static_cast<float>(lz) + 0.5F;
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

                    const std::int32_t wx = world_ox + lx;
                    const std::int32_t wz = world_oz + lz;
                    for (const auto& f : all_faces) {
                        const std::uint16_t neighbor_id =
                            world.get_block_id(wx + f.dx, wy + f.dy, wz + f.dz);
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
                            world,
                            wx, wy, wz,
                            static_cast<float>(lx),
                            static_cast<float>(wy),
                            static_cast<float>(lz),
                            f,
                            terrain_tile_index(id, f.face),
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

    const std::int32_t world_ox = chunk_x * 16;
    const std::int32_t world_oz = chunk_z * 16;

    for (std::size_t s = 0; s < world::chunk_section_count; ++s) {
        if (!col->sections[s].has_value()) {
            continue;
        }
        const int base_y = static_cast<int>(s) * 16;
        for (int ly = 0; ly < 16; ++ly) {
            const int wy = base_y + ly;
            for (int lz = 0; lz < 16; ++lz) {
                for (int lx = 0; lx < 16; ++lx) {
                    const std::uint16_t id = col->get_block_id(lx, wy, lz);
                    if (!is_translucent_block(id)) {
                        continue;
                    }
                    const bool is_water = (id == 8U || id == 9U);
                    const bool is_ice = (id == 79U);
                    const std::uint8_t tr = is_water ? 64U : (is_ice ? 160U : 255U);
                    const std::uint8_t tg = is_water ? 118U : (is_ice ? 200U : 255U);
                    const std::uint8_t tb = is_water ? 230U : 255U;
                    const std::uint8_t ta = is_water ? 178U : (is_ice ? 190U : 220U);

                    const std::int32_t wx = world_ox + lx;
                    const std::int32_t wz = world_oz + lz;
                    for (const auto& f : all_faces) {
                        const std::uint16_t nid =
                            world.get_block_id(wx + f.dx, wy + f.dy, wz + f.dz);
                        if (nid == id || registries::get_block_info(nid).opaque) {
                            continue;
                        }
                        if (is_water && (nid == 8U || nid == 9U)) {
                            continue;
                        }
                        append_quad(
                            mesh,
                            world,
                            wx, wy, wz,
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

}  // namespace mc125::render
