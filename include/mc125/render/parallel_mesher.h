#pragma once

#include "mc125/render/chunk_mesher.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <utility>
#include <vector>

namespace mc125::render {

struct chunk_coord {
    std::int32_t x{0};
    std::int32_t z{0};
};

// Builds opaque chunk meshes in parallel across a read-only world_cache snapshot.
// Output order matches coords exactly; each chunk writes only to its own slot.
[[nodiscard]] inline std::vector<chunk_mesh> build_chunk_meshes_parallel(
    const world::world_cache& world,
    const std::vector<chunk_coord>& coords,
    const mesh_options& options = {},
    std::size_t max_threads = 0) {
    std::vector<chunk_mesh> out(coords.size());
    if (coords.empty()) {
        return out;
    }

    std::size_t hw = static_cast<std::size_t>(std::thread::hardware_concurrency());
    if (hw == 0U) {
        hw = 2U;
    }
    const std::size_t cap = (max_threads == 0U) ? hw : max_threads;
    const std::size_t worker_count = std::min({cap, coords.size(), std::size_t{16}});

    if (worker_count <= 1U || coords.size() <= 1U) {
        for (std::size_t i = 0; i < coords.size(); ++i) {
            out[i] = build_chunk_mesh(world, coords[i].x, coords[i].z, options);
        }
        return out;
    }

    std::atomic<std::size_t> next_index{0};
    std::vector<std::thread> workers;
    workers.reserve(worker_count);
    for (std::size_t w = 0; w < worker_count; ++w) {
        workers.emplace_back([&]() {
            for (;;) {
                const std::size_t i = next_index.fetch_add(1U, std::memory_order_relaxed);
                if (i >= coords.size()) {
                    break;
                }
                out[i] = build_chunk_mesh(world, coords[i].x, coords[i].z, options);
            }
        });
    }
    for (auto& t : workers) {
        t.join();
    }
    return out;
}

}  // namespace mc125::render
