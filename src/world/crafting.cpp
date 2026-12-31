#include "mc125/world/crafting.h"

#include <array>

namespace mc125::world {

namespace {

constexpr std::int16_t X = -1;

// Essential vanilla MC 1.2.5 shaped recipes (log=17, planks=5, stick=280, coal=263,
// cobble=4, torch=50, workbench=58, furnace=61, chest=54, tools 268-275).
constexpr std::array<crafting_recipe, 12> k_recipes{{
    // 1 log -> 4 planks
    {1, 1, {17, X, X, X, X, X, X, X, X}, item_stack{5, 4, 0}},
    // 2 planks vertical -> 4 sticks
    {1, 2, {5, 5, X, X, X, X, X, X, X}, item_stack{280, 4, 0}},
    // 4 planks -> crafting table
    {2, 2, {5, 5, 5, 5, X, X, X, X, X}, item_stack{58, 1, 0}},
    // coal over stick -> 4 torches
    {1, 2, {263, 280, X, X, X, X, X, X, X}, item_stack{50, 4, 0}},
    // wooden pickaxe
    {3, 3, {5, 5, 5, X, 280, X, X, 280, X}, item_stack{270, 1, 0}},
    // wooden sword
    {1, 3, {5, 5, 280, X, X, X, X, X, X}, item_stack{268, 1, 0}},
    // wooden shovel
    {1, 3, {5, 280, 280, X, X, X, X, X, X}, item_stack{269, 1, 0}},
    // stone pickaxe
    {3, 3, {4, 4, 4, X, 280, X, X, 280, X}, item_stack{274, 1, 0}},
    // stone sword
    {1, 3, {4, 4, 280, X, X, X, X, X, X}, item_stack{272, 1, 0}},
    // stone shovel
    {1, 3, {4, 280, 280, X, X, X, X, X, X}, item_stack{273, 1, 0}},
    // furnace (8 cobble ring)
    {3, 3, {4, 4, 4, 4, X, 4, 4, 4, 4}, item_stack{61, 1, 0}},
    // chest (8 planks ring)
    {3, 3, {5, 5, 5, 5, X, 5, 5, 5, 5}, item_stack{54, 1, 0}},
}};

bool matches_at(const crafting_grid& grid, const crafting_recipe& rec, int ox, int oy) noexcept {
    for (int gy = 0; gy < grid.height; ++gy) {
        for (int gx = 0; gx < grid.width; ++gx) {
            const int rx = gx - ox;
            const int ry = gy - oy;
            const bool inside = (rx >= 0 && ry >= 0 && rx < rec.width && ry < rec.height);
            const std::int16_t expected = inside
                                              ? rec.pattern[static_cast<std::size_t>(ry * rec.width + rx)]
                                              : static_cast<std::int16_t>(-1);
            if (grid.at(gx, gy) != expected) {
                return false;
            }
        }
    }
    return true;
}

}  // namespace

std::optional<item_stack> match_crafting_recipe(const crafting_grid& grid) noexcept {
    if (grid.width <= 0 || grid.height <= 0 ||
        grid.cells.size() != static_cast<std::size_t>(grid.width * grid.height)) {
        return std::nullopt;
    }
    for (const auto& rec : k_recipes) {
        if (rec.width > grid.width || rec.height > grid.height) continue;
        for (int oy = 0; oy <= grid.height - rec.height; ++oy) {
            for (int ox = 0; ox <= grid.width - rec.width; ++ox) {
                if (matches_at(grid, rec, ox, oy)) {
                    return rec.result;
                }
            }
        }
    }
    return std::nullopt;
}

}  // namespace mc125::world
