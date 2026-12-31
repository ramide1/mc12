#include "mc125/world/crafting.h"

#include <array>

namespace mc125::world {

namespace {

constexpr std::int16_t X = -1;

// Vanilla MC 1.2.5 shaped recipes.
// IDs: log=17, planks=5, stick=280, coal=263, cobble=4, stone=1, sand=12, glass=20,
// iron=265, gold=266, diamond=264, string=287, leather=334, feather=288, flint=318,
// wool=35, torch=50, workbench=58, furnace=61, chest=54, ladder=65, fence=85, door=324,
// bucket=325, shears=359, bed=355, bow=261, arrow=262.
constexpr std::array<crafting_recipe, 36> k_recipes{{
    // Basics
    {1, 1, {17, X, X, X, X, X, X, X, X}, item_stack{5, 4, 0}},          // planks
    {1, 2, {5, 5, X, X, X, X, X, X, X}, item_stack{280, 4, 0}},         // sticks
    {2, 2, {5, 5, 5, 5, X, X, X, X, X}, item_stack{58, 1, 0}},          // crafting table
    {1, 2, {263, 280, X, X, X, X, X, X, X}, item_stack{50, 4, 0}},      // torches
    {3, 3, {4, 4, 4, 4, X, 4, 4, 4, 4}, item_stack{61, 1, 0}},          // furnace
    {3, 3, {5, 5, 5, 5, X, 5, 5, 5, 5}, item_stack{54, 1, 0}},          // chest
    {3, 3, {280, X, 280, 280, 280, 280, 280, X, 280}, item_stack{65, 3, 0}},  // ladder
    {3, 2, {280, 280, 280, 280, 280, 280, X, X, X}, item_stack{85, 2, 0}},    // fence
    {2, 3, {5, 5, 5, 5, 5, 5, X, X, X}, item_stack{324, 1, 0}},         // wooden door
    {3, 2, {265, X, 265, X, 265, X, X, X, X}, item_stack{325, 1, 0}},   // bucket
    {2, 2, {X, 265, 265, X, X, X, X, X, X}, item_stack{359, 1, 0}},     // shears
    {3, 2, {35, 35, 35, 5, 5, 5, X, X, X}, item_stack{355, 1, 0}},      // bed
    {3, 3, {X, 280, 287, 280, X, 287, X, 280, 287}, item_stack{261, 1, 0}},   // bow
    {1, 3, {318, 280, 288, X, X, X, X, X, X}, item_stack{262, 4, 0}},   // arrows
    {3, 3, {265, X, 265, 265, 280, 265, 265, X, 265}, item_stack{66, 16, 0}}, // rails

    // Wood tools
    {3, 3, {5, 5, 5, X, 280, X, X, 280, X}, item_stack{270, 1, 0}},
    {2, 3, {5, 5, 5, 280, X, 280, X, X, X}, item_stack{271, 1, 0}},
    {1, 3, {5, 5, 280, X, X, X, X, X, X}, item_stack{268, 1, 0}},
    {1, 3, {5, 280, 280, X, X, X, X, X, X}, item_stack{269, 1, 0}},
    {2, 3, {5, 5, X, 280, X, 280, X, X, X}, item_stack{290, 1, 0}},

    // Stone tools
    {3, 3, {4, 4, 4, X, 280, X, X, 280, X}, item_stack{274, 1, 0}},
    {2, 3, {4, 4, 4, 280, X, 280, X, X, X}, item_stack{275, 1, 0}},
    {1, 3, {4, 4, 280, X, X, X, X, X, X}, item_stack{272, 1, 0}},
    {1, 3, {4, 280, 280, X, X, X, X, X, X}, item_stack{273, 1, 0}},
    {2, 3, {4, 4, X, 280, X, 280, X, X, X}, item_stack{291, 1, 0}},

    // Iron tools
    {3, 3, {265, 265, 265, X, 280, X, X, 280, X}, item_stack{257, 1, 0}},
    {2, 3, {265, 265, 265, 280, X, 280, X, X, X}, item_stack{258, 1, 0}},
    {1, 3, {265, 265, 280, X, X, X, X, X, X}, item_stack{267, 1, 0}},
    {1, 3, {265, 280, 280, X, X, X, X, X, X}, item_stack{256, 1, 0}},

    // Diamond tools
    {3, 3, {264, 264, 264, X, 280, X, X, 280, X}, item_stack{278, 1, 0}},
    {2, 3, {264, 264, 264, 280, X, 280, X, X, X}, item_stack{279, 1, 0}},
    {1, 3, {264, 264, 280, X, X, X, X, X, X}, item_stack{276, 1, 0}},
    {1, 3, {264, 280, 280, X, X, X, X, X, X}, item_stack{277, 1, 0}},

    // Iron armor (chestplate, leggings, helmet)
    {3, 3, {265, X, 265, 265, 265, 265, 265, 265, 265}, item_stack{307, 1, 0}},
    {3, 3, {265, 265, 265, 265, X, 265, 265, X, 265}, item_stack{308, 1, 0}},
    {3, 2, {265, 265, 265, 265, X, 265, X, X, X}, item_stack{306, 1, 0}},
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

std::optional<item_stack> match_smelting_recipe(std::int16_t input_item_id) noexcept {
    switch (input_item_id) {
        case 15:  return item_stack{265, 1, 0};  // iron ore -> iron ingot
        case 14:  return item_stack{266, 1, 0};  // gold ore -> gold ingot
        case 12:  return item_stack{20, 1, 0};   // sand -> glass
        case 4:   return item_stack{1, 1, 0};    // cobble -> stone
        case 17:  return item_stack{263, 1, 1};  // log -> charcoal
        case 56:  return item_stack{264, 1, 0};  // diamond ore -> diamond
        case 16:  return item_stack{263, 1, 0};  // coal ore -> coal
        case 319: return item_stack{320, 1, 0};  // raw porkchop -> cooked
        case 363: return item_stack{364, 1, 0};  // raw beef -> steak
        case 365: return item_stack{366, 1, 0};  // raw chicken -> cooked
        case 349: return item_stack{350, 1, 0};  // raw fish -> cooked
        default:  return std::nullopt;
    }
}

}  // namespace mc125::world
