#include "mc125/render/chunk_mesher.h"

#include "mc125/registries/blocks.h"

#include <array>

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

void append_quad(chunk_mesh& mesh, float bx, float by, float bz, const face_desc& f,
                 std::uint8_t tile_idx) {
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

    const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
    for (std::size_t i = 0; i < 4U; ++i) {
        mesh.vertices.push_back(chunk_vertex{
            bx + f.corners[i][0],
            by + f.corners[i][1],
            bz + f.corners[i][2],
            uvs[i][0],
            uvs[i][1],
            f.shade});
    }
    mesh.indices.push_back(base + 0U);
    mesh.indices.push_back(base + 1U);
    mesh.indices.push_back(base + 2U);
    mesh.indices.push_back(base + 0U);
    mesh.indices.push_back(base + 2U);
    mesh.indices.push_back(base + 3U);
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
    std::int32_t chunk_z) {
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
                    if (info.shape != registries::block_render_shape::full_cube) {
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
                        append_quad(
                            mesh,
                            static_cast<float>(lx),
                            static_cast<float>(wy),
                            static_cast<float>(lz),
                            f,
                            terrain_tile_index(id, f.face));
                    }
                }
            }
        }
    }

    return mesh;
}

}  // namespace mc125::render
