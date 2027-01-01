#include "mc125/world/crafting.h"

#include <array>

namespace mc125::world {

namespace {

constexpr std::int16_t X = -1;

// Vanilla MC 1.2.5 shaped recipes.
constexpr std::array<crafting_recipe, 125> k_recipes{{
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
    {2, 3, {265, 265, X, 280, X, 280, X, X, X}, item_stack{292, 1, 0}},

    // Diamond tools
    {3, 3, {264, 264, 264, X, 280, X, X, 280, X}, item_stack{278, 1, 0}},
    {2, 3, {264, 264, 264, 280, X, 280, X, X, X}, item_stack{279, 1, 0}},
    {1, 3, {264, 264, 280, X, X, X, X, X, X}, item_stack{276, 1, 0}},
    {1, 3, {264, 280, 280, X, X, X, X, X, X}, item_stack{277, 1, 0}},
    {2, 3, {264, 264, X, 280, X, 280, X, X, X}, item_stack{293, 1, 0}},

    // Gold tools
    {3, 3, {266, 266, 266, X, 280, X, X, 280, X}, item_stack{285, 1, 0}},
    {2, 3, {266, 266, 266, 280, X, 280, X, X, X}, item_stack{286, 1, 0}},
    {1, 3, {266, 266, 280, X, X, X, X, X, X}, item_stack{283, 1, 0}},
    {1, 3, {266, 280, 280, X, X, X, X, X, X}, item_stack{284, 1, 0}},
    {2, 3, {266, 266, X, 280, X, 280, X, X, X}, item_stack{294, 1, 0}},

    // Leather armor
    {3, 3, {334, X, 334, 334, 334, 334, 334, 334, 334}, item_stack{299, 1, 0}},
    {3, 3, {334, 334, 334, 334, X, 334, 334, X, 334}, item_stack{300, 1, 0}},
    {3, 2, {334, 334, 334, 334, X, 334, X, X, X}, item_stack{298, 1, 0}},
    {3, 2, {334, X, 334, 334, X, 334, X, X, X}, item_stack{301, 1, 0}},

    // Iron armor
    {3, 3, {265, X, 265, 265, 265, 265, 265, 265, 265}, item_stack{307, 1, 0}},
    {3, 3, {265, 265, 265, 265, X, 265, 265, X, 265}, item_stack{308, 1, 0}},
    {3, 2, {265, 265, 265, 265, X, 265, X, X, X}, item_stack{306, 1, 0}},
    {3, 2, {265, X, 265, 265, X, 265, X, X, X}, item_stack{309, 1, 0}},

    // Diamond armor
    {3, 3, {264, X, 264, 264, 264, 264, 264, 264, 264}, item_stack{311, 1, 0}},
    {3, 3, {264, 264, 264, 264, X, 264, 264, X, 264}, item_stack{312, 1, 0}},
    {3, 2, {264, 264, 264, 264, X, 264, X, X, X}, item_stack{310, 1, 0}},
    {3, 2, {264, X, 264, 264, X, 264, X, X, X}, item_stack{313, 1, 0}},

    // Gold armor
    {3, 3, {266, X, 266, 266, 266, 266, 266, 266, 266}, item_stack{315, 1, 0}},
    {3, 3, {266, 266, 266, 266, X, 266, 266, X, 266}, item_stack{316, 1, 0}},
    {3, 2, {266, 266, 266, 266, X, 266, X, X, X}, item_stack{314, 1, 0}},
    {3, 2, {266, X, 266, 266, X, 266, X, X, X}, item_stack{317, 1, 0}},

    // Building, utility & redstone recipes
    {2, 2, {12, 12, 12, 12, X, X, X, X, X}, item_stack{24, 1, 0}},       // sandstone
    {2, 2, {1, 1, 1, 1, X, X, X, X, X}, item_stack{98, 4, 0}},           // stone bricks
    {2, 2, {336, 336, 336, 336, X, X, X, X, X}, item_stack{45, 1, 0}},   // brick block
    {3, 3, {5, 5, 5, 340, 340, 340, 5, 5, 5}, item_stack{47, 1, 0}},     // bookshelf
    {3, 3, {265, 265, 265, 265, 265, 265, 265, 265, 265}, item_stack{42, 1, 0}}, // iron block
    {3, 3, {266, 266, 266, 266, 266, 266, 266, 266, 266}, item_stack{41, 1, 0}}, // gold block
    {3, 3, {264, 264, 264, 264, 264, 264, 264, 264, 264}, item_stack{57, 1, 0}}, // diamond block
    {3, 2, {20, 20, 20, 20, 20, 20, X, X, X}, item_stack{102, 16, 0}},   // glass pane
    {3, 2, {265, 265, 265, 265, 265, 265, X, X, X}, item_stack{101, 16, 0}}, // iron bars
    {3, 3, {5, 5, 5, 5, 5, 5, X, 280, X}, item_stack{323, 1, 0}},        // sign
    {3, 2, {5, X, 5, 5, 5, 5, X, X, X}, item_stack{333, 1, 0}},          // boat
    {3, 2, {265, X, 265, 265, 265, 265, X, X, X}, item_stack{328, 1, 0}},// minecart
    {3, 3, {289, 12, 289, 12, 289, 12, 289, 12, 289}, item_stack{46, 1, 0}}, // TNT
    {3, 3, {5, 5, 5, 4, 265, 4, 4, 331, 4}, item_stack{33, 1, 0}},       // piston
    {1, 2, {341, 33, X, X, X, X, X, X, X}, item_stack{29, 1, 0}},        // sticky piston
    {3, 2, {76, 331, 76, 1, 1, 1, X, X, X}, item_stack{356, 1, 0}},      // repeater
    {3, 3, {4, 4, 4, 4, 261, 4, 4, 331, 4}, item_stack{23, 1, 0}},       // dispenser
    {3, 3, {5, 5, 5, 5, 331, 5, 5, 5, 5}, item_stack{25, 1, 0}},         // note block
    {3, 3, {X, 340, X, 264, 49, 264, 49, 49, 49}, item_stack{116, 1, 0}}, // enchanting table
    {3, 2, {X, 369, X, 4, 4, 4, X, X, X}, item_stack{379, 1, 0}},        // brewing stand
    {3, 2, {20, X, 20, X, 20, X, X, X, X}, item_stack{374, 3, 0}},       // glass bottle

    // Additional vanilla MC 1.2.5 shaped recipes
    {1, 2, {280, 4, X, X, X, X, X, X, X}, item_stack{69, 1, 0}},         // lever
    {1, 2, {1, 1, X, X, X, X, X, X, X}, item_stack{77, 1, 0}},           // stone button
    {2, 1, {1, 1, X, X, X, X, X, X, X}, item_stack{70, 1, 0}},           // stone pressure plate
    {2, 1, {5, 5, X, X, X, X, X, X, X}, item_stack{72, 1, 0}},           // wooden pressure plate
    {2, 3, {265, 265, 265, 265, 265, 265, X, X, X}, item_stack{330, 1, 0}}, // iron door
    {3, 2, {5, 5, 5, 5, 5, 5, X, X, X}, item_stack{96, 2, 0}},           // trapdoor
    {3, 2, {280, 5, 280, 280, 5, 280, X, X, X}, item_stack{107, 1, 0}},  // fence gate
    {3, 3, {5, 5, 5, 5, 264, 5, 5, 5, 5}, item_stack{84, 1, 0}},         // jukebox
    {3, 3, {266, X, 266, 266, 280, 266, 266, 331, 266}, item_stack{27, 6, 0}}, // powered rail
    {3, 3, {265, X, 265, 265, 70, 265, 265, 331, 265}, item_stack{28, 6, 0}},  // detector rail
    {1, 2, {331, 280, X, X, X, X, X, X, X}, item_stack{76, 1, 0}},       // redstone torch
    {3, 3, {X, 331, X, 331, 89, 331, X, 331, X}, item_stack{123, 1, 0}}, // redstone lamp
    {2, 2, {348, 348, 348, 348, X, X, X, X, X}, item_stack{89, 1, 0}},   // glowstone
    {3, 3, {351, 351, 351, 351, 351, 351, 351, 351, 351}, item_stack{22, 1, 0}}, // lapis block
    {3, 3, {265, X, 265, 265, X, 265, 265, 265, 265}, item_stack{380, 1, 0}},    // cauldron
    {3, 3, {X, 265, X, 265, 331, 265, X, 265, X}, item_stack{345, 1, 0}}, // compass
    {3, 3, {X, 266, X, 266, 331, 266, X, 266, X}, item_stack{347, 1, 0}}, // clock
    {3, 3, {339, 339, 339, 339, 345, 339, 339, 339, 339}, item_stack{358, 1, 0}}, // map
    {3, 3, {X, X, 280, X, 280, 287, 280, X, 287}, item_stack{346, 1, 0}}, // fishing rod
    {3, 3, {280, 280, 280, 280, 35, 280, 280, 280, 280}, item_stack{321, 1, 0}},  // painting
    {3, 2, {5, X, 5, X, 5, X, X, X, X}, item_stack{281, 4, 0}},          // bowl
    {1, 2, {54, 328, X, X, X, X, X, X, X}, item_stack{342, 1, 0}},       // chest minecart
    {1, 2, {61, 328, X, X, X, X, X, X, X}, item_stack{343, 1, 0}},       // furnace minecart
    {3, 1, {296, 296, 296, X, X, X, X, X, X}, item_stack{297, 1, 0}},    // bread
    {3, 1, {296, 351, 296, X, X, X, X, X, X}, item_stack{357, 8, 0}},    // cookie
    {3, 3, {335, 335, 335, 353, 344, 353, 296, 296, 296}, item_stack{354, 1, 0}}, // cake
    {3, 3, {371, 371, 371, 371, 260, 371, 371, 371, 371}, item_stack{322, 1, 0}}, // golden apple
    {3, 3, {371, 371, 371, 371, 371, 371, 371, 371, 371}, item_stack{266, 1, 0}}, // gold ingot
    {3, 1, {338, 338, 338, X, X, X, X, X, X}, item_stack{339, 3, 0}},    // paper
    {1, 3, {339, 339, 339, X, X, X, X, X, X}, item_stack{340, 1, 0}},    // book
    {3, 1, {1, 1, 1, X, X, X, X, X, X}, item_stack{44, 6, 0}},           // stone slab
    {3, 3, {4, X, X, 4, 4, X, 4, 4, 4}, item_stack{67, 4, 0}},           // cobble stairs
    {3, 3, {5, X, X, 5, 5, X, 5, 5, 5}, item_stack{53, 4, 0}},           // wood stairs
    {3, 2, {112, 112, 112, 112, 112, 112, X, X, X}, item_stack{113, 6, 0}}, // nether brick fence
    {3, 3, {360, 360, 360, 360, 360, 360, 360, 360, 360}, item_stack{103, 1, 0}}, // melon block
    {1, 2, {86, 50, X, X, X, X, X, X, X}, item_stack{91, 1, 0}},         // jack o'lantern
    {2, 2, {332, 332, 332, 332, X, X, X, X, X}, item_stack{80, 1, 0}},   // snow block
    {2, 2, {337, 337, 337, 337, X, X, X, X, X}, item_stack{82, 1, 0}},   // clay block
    {2, 2, {287, 287, 287, 287, X, X, X, X, X}, item_stack{35, 1, 0}},  // wool from string
    {3, 1, {24, 24, 24, X, X, X, X, X, X}, item_stack{44, 6, 1}},       // sandstone slab
    {3, 1, {5, 5, 5, X, X, X, X, X, X}, item_stack{44, 6, 2}},          // wooden slab
    {3, 1, {4, 4, 4, X, X, X, X, X, X}, item_stack{44, 6, 3}},          // cobblestone slab
    {3, 1, {45, 45, 45, X, X, X, X, X, X}, item_stack{44, 6, 4}},       // brick slab
    {3, 1, {98, 98, 98, X, X, X, X, X, X}, item_stack{44, 6, 5}},       // stone brick slab
    {3, 3, {45, X, X, 45, 45, X, 45, 45, 45}, item_stack{108, 4, 0}},   // brick stairs
    {3, 3, {98, X, X, 98, 98, X, 98, 98, 98}, item_stack{109, 4, 0}},   // stone brick stairs
    {3, 3, {112, X, X, 112, 112, X, 112, 112, 112}, item_stack{114, 4, 0}}, // nether brick stairs
    {2, 2, {24, 24, 24, 24, X, X, X, X, X}, item_stack{24, 4, 2}},         // smooth sandstone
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

bool has_multiset_3(std::int16_t a, std::int16_t b, std::int16_t c,
                    std::int16_t x, std::int16_t y, std::int16_t z) noexcept {
    std::array<std::int16_t, 3> u{a, b, c};
    std::array<std::int16_t, 3> v{x, y, z};
    auto sort3 = [](std::array<std::int16_t, 3>& s) {
        if (s[0] > s[1]) std::swap(s[0], s[1]);
        if (s[1] > s[2]) std::swap(s[1], s[2]);
        if (s[0] > s[1]) std::swap(s[0], s[1]);
    };
    sort3(u);
    sort3(v);
    return u == v;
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
    // Shapeless vanilla MC 1.2.5 recipes
    int non_empty = 0;
    std::int16_t a = -1;
    std::int16_t b = -1;
    std::int16_t c = -1;
    for (const auto id : grid.cells) {
        if (id >= 0) {
            if (non_empty == 0) a = id;
            else if (non_empty == 1) b = id;
            else if (non_empty == 2) c = id;
            ++non_empty;
        }
    }
    if (non_empty == 1) {
        if (a == 369) return item_stack{377, 2, 0};  // blaze rod -> blaze powder
        if (a == 42)  return item_stack{265, 9, 0};  // iron block -> iron ingots
        if (a == 41)  return item_stack{266, 9, 0};  // gold block -> gold ingots
        if (a == 57)  return item_stack{264, 9, 0};  // diamond block -> diamonds
        if (a == 266) return item_stack{371, 9, 0};  // gold ingot -> gold nuggets
        if (a == 338) return item_stack{353, 1, 0};  // sugar cane -> sugar
        if (a == 86)  return item_stack{361, 4, 0};  // pumpkin -> pumpkin seeds
        if (a == 360) return item_stack{362, 1, 0};  // melon slice -> melon seeds
        if (a == 352) return item_stack{351, 3, 15}; // bone -> bone meal
        if (a == 37)  return item_stack{351, 2, 11}; // dandelion -> dandelion yellow
        if (a == 38)  return item_stack{351, 2, 1};  // rose -> rose red
        if (a == 22)  return item_stack{351, 9, 4};  // lapis block -> lapis lazuli
    } else if (non_empty == 2) {
        if ((a == 265 && b == 318) || (a == 318 && b == 265)) return item_stack{259, 1, 0};  // flint & steel
        if ((a == 368 && b == 377) || (a == 377 && b == 368)) return item_stack{381, 1, 0};  // eye of ender
        if ((a == 360 && b == 371) || (a == 371 && b == 360)) return item_stack{382, 1, 0};  // glistering melon
        if ((a == 341 && b == 377) || (a == 377 && b == 341)) return item_stack{378, 1, 0};  // magma cream
        if ((a == 35 && b == 351) || (a == 351 && b == 35)) return item_stack{35, 1, 0};     // dye wool
    } else if (non_empty == 3) {
        if (has_multiset_3(a, b, c, 375, 39, 353)) return item_stack{376, 1, 0};   // fermented spider eye
        if (has_multiset_3(a, b, c, 289, 263, 377)) return item_stack{385, 3, 0};  // fire charge
        if (has_multiset_3(a, b, c, 281, 39, 40)) return item_stack{282, 1, 0};    // mushroom stew
    }
    return std::nullopt;
}

std::optional<item_stack> dye_wool_result(std::int16_t dye_meta) noexcept {
    if (dye_meta < 0 || dye_meta > 15) {
        return std::nullopt;
    }
    return item_stack{35, 1, static_cast<std::int16_t>(15 - dye_meta)};
}

std::optional<item_stack> combine_dye_recipes(std::int16_t meta_a,
                                              std::int16_t meta_b) noexcept {
    if (meta_a < 0 || meta_a > 15 || meta_b < 0 || meta_b > 15) {
        return std::nullopt;
    }
    const std::int16_t lo = meta_a < meta_b ? meta_a : meta_b;
    const std::int16_t hi = meta_a < meta_b ? meta_b : meta_a;
    // Vanilla MC 1.2.5 dye combinations (dye item 351).
    if (lo == 1 && hi == 11) return item_stack{351, 2, 14}; // red + yellow -> orange
    if (lo == 1 && hi == 15) return item_stack{351, 2, 9};  // red + white -> pink
    if (lo == 1 && hi == 4)  return item_stack{351, 2, 5};  // red + blue -> purple
    if (lo == 2 && hi == 15) return item_stack{351, 2, 10}; // green + white -> lime
    if (lo == 2 && hi == 4)  return item_stack{351, 2, 6};  // green + blue -> cyan
    if (lo == 0 && hi == 15) return item_stack{351, 2, 8};  // black + white -> gray
    if (lo == 8 && hi == 15) return item_stack{351, 2, 7};  // gray + white -> light gray
    if (lo == 4 && hi == 15) return item_stack{351, 2, 12}; // blue + white -> light blue
    if (lo == 5 && hi == 9)  return item_stack{351, 2, 13}; // purple + pink -> magenta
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
        case 337: return item_stack{336, 1, 0};  // clay ball -> brick
        case 81:  return item_stack{351, 1, 2};  // cactus -> cactus green
        case 87:  return item_stack{405, 1, 0};  // netherrack -> nether brick
        case 73:  return item_stack{331, 1, 0};  // redstone ore -> dust
        case 21:  return item_stack{351, 1, 4};  // lapis ore -> lapis dye
        default:  return std::nullopt;
    }
}

}  // namespace mc125::world
