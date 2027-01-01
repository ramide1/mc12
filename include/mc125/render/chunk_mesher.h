#pragma once

#include "mc125/world/chunk.h"

#include <cstdint>
#include <vector>

namespace mc125::render {

struct biome_tint {
    float r{1.0F};
    float g{1.0F};
    float b{1.0F};
};
// Returns approximate vanilla MC 1.2.5 foliage/grass tint RGB for a biome ID.
[[nodiscard]] biome_tint biome_tint_for_id(std::uint8_t biome_id) noexcept;

enum class block_face : std::uint8_t {
    neg_x = 0,
    pos_x = 1,
    neg_y = 2,
    pos_y = 3,
    neg_z = 4,
    pos_z = 5
};

struct chunk_vertex {
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
    float u{0.0F};
    float v{0.0F};
    std::uint8_t block_light{0};  // 0..15 (interpolated when smooth_lighting=true)
    std::uint8_t sky_light{15};   // 0..15 (interpolated when smooth_lighting=true)
    std::uint8_t shade{255};      // combined directional face shade * light * AO (0..255)
    std::uint8_t r{255};          // vertex color tint (biome tint for grass/leaves, water/ice)
    std::uint8_t g{255};
    std::uint8_t b{255};
    std::uint8_t a{255};          // alpha (255 opaque, <255 translucent pass)
};

struct mesh_options {
    bool smooth_lighting{true};
};

struct chunk_mesh {
    std::vector<chunk_vertex> vertices;
    std::vector<std::uint32_t> indices;

    [[nodiscard]] std::size_t quad_count() const noexcept {
        return indices.size() / 6U;
    }
};

// Maps vanilla MC 1.2.5 block IDs to 16x16 terrain.png tile index (0..255).
[[nodiscard]] std::uint8_t terrain_tile_index(std::uint16_t block_id, block_face face) noexcept;

// Generates an indexed triangle mesh with neighbor-aware opaque face culling,
// block_light/sky_light sampling, and optional smooth shading (vertex AO + light interpolation).
// Coordinates are relative to chunk origin (chunk_x*16, 0, chunk_z*16).
[[nodiscard]] chunk_mesh build_chunk_mesh(
    const world::world_cache& world,
    std::int32_t chunk_x,
    std::int32_t chunk_z,
    const mesh_options& options);

[[nodiscard]] chunk_mesh build_chunk_mesh(
    const world::world_cache& world,
    std::int32_t chunk_x,
    std::int32_t chunk_z);

// Returns true for blocks rendered in the alpha-blended translucent pass (water, glass, ice).
[[nodiscard]] bool is_translucent_block(std::uint16_t block_id) noexcept;

// Generates an alpha-blended mesh for translucent blocks (water 8/9, glass 20, ice 79).
[[nodiscard]] chunk_mesh build_chunk_translucent_mesh(
    const world::world_cache& world,
    std::int32_t chunk_x,
    std::int32_t chunk_z,
    const mesh_options& options = {});

// Sorts quads (6 indices per quad) in a translucent mesh back-to-front relative to local camera coords.
void sort_translucent_mesh_back_to_front(
    chunk_mesh& mesh,
    float local_cam_x,
    float local_cam_y,
    float local_cam_z);

}  // namespace mc125::render
