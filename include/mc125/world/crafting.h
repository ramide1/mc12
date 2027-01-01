#pragma once

#include "mc125/world/inventory.h"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace mc125::world {

// Minimal crafting grid (2x2 player inventory or 3x3 crafting table).
struct crafting_grid {
    int width{2};
    int height{2};
    std::vector<std::int16_t> cells;  // row-major, -1 = empty

    crafting_grid() : cells(4U, -1) {}
    crafting_grid(int w, int h) : width(w), height(h), cells(static_cast<std::size_t>(w * h), -1) {}

    [[nodiscard]] std::int16_t at(int x, int y) const noexcept {
        if (x < 0 || y < 0 || x >= width || y >= height) return -1;
        return cells[static_cast<std::size_t>(y * width + x)];
    }

    void set(int x, int y, std::int16_t item_id) noexcept {
        if (x < 0 || y < 0 || x >= width || y >= height) return;
        cells[static_cast<std::size_t>(y * width + x)] = item_id;
    }
};

struct crafting_recipe {
    int width{0};
    int height{0};
    std::array<std::int16_t, 9> pattern{-1, -1, -1, -1, -1, -1, -1, -1, -1};
    item_stack result{};
};

// Matches vanilla MC 1.2.5 shaped recipes against any 2x2 or 3x3 grid.
[[nodiscard]] std::optional<item_stack> match_crafting_recipe(const crafting_grid& grid) noexcept;

// Computes wool block result (35) for a vanilla MC 1.2.5 dye metadata (0..15).
[[nodiscard]] std::optional<item_stack> dye_wool_result(std::int16_t dye_meta) noexcept;

// Computes combined dye result (351) for two vanilla MC 1.2.5 dye metadata values (0..15).
[[nodiscard]] std::optional<item_stack> combine_dye_recipes(std::int16_t meta_a,
                                                            std::int16_t meta_b) noexcept;

// Returns the furnace smelting result for a vanilla MC 1.2.5 input item ID.
[[nodiscard]] std::optional<item_stack> match_smelting_recipe(std::int16_t input_item_id) noexcept;

}  // namespace mc125::world
