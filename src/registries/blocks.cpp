#include "mc125/registries/blocks.h"

#include <array>

namespace mc125::registries {

namespace {

constexpr block_info air_block{0, "air", false, false, 0, 0, block_render_shape::none};
constexpr block_info unknown_block{0, "unknown", false, false, 0, 0, block_render_shape::none};

constexpr std::array<block_info, 125> make_vanilla_blocks() noexcept {
    std::array<block_info, 125> t{};
    for (std::size_t i = 0; i < t.size(); ++i) {
        t[i] = block_info{static_cast<std::uint8_t>(i), "unknown", false, false, 0, 0, block_render_shape::none};
    }
    auto set = [&](std::uint8_t id, std::string_view name, bool solid, bool opaque,
                   std::uint8_t opacity, std::uint8_t emission, block_render_shape shape) {
        t[id] = block_info{id, name, solid, opaque, opacity, emission, shape};
    };

    set(0, "air", false, false, 0, 0, block_render_shape::none);
    set(1, "stone", true, true, 15, 0, block_render_shape::full_cube);
    set(2, "grass", true, true, 15, 0, block_render_shape::full_cube);
    set(3, "dirt", true, true, 15, 0, block_render_shape::full_cube);
    set(4, "cobblestone", true, true, 15, 0, block_render_shape::full_cube);
    set(5, "planks", true, true, 15, 0, block_render_shape::full_cube);
    set(6, "sapling", false, false, 0, 0, block_render_shape::cross);
    set(7, "bedrock", true, true, 15, 0, block_render_shape::full_cube);
    set(8, "flowing_water", false, false, 3, 0, block_render_shape::liquid);
    set(9, "water", false, false, 3, 0, block_render_shape::liquid);
    set(10, "flowing_lava", false, false, 0, 15, block_render_shape::liquid);
    set(11, "lava", false, false, 0, 15, block_render_shape::liquid);
    set(12, "sand", true, true, 15, 0, block_render_shape::full_cube);
    set(13, "gravel", true, true, 15, 0, block_render_shape::full_cube);
    set(14, "gold_ore", true, true, 15, 0, block_render_shape::full_cube);
    set(15, "iron_ore", true, true, 15, 0, block_render_shape::full_cube);
    set(16, "coal_ore", true, true, 15, 0, block_render_shape::full_cube);
    set(17, "log", true, true, 15, 0, block_render_shape::full_cube);
    set(18, "leaves", true, false, 1, 0, block_render_shape::full_cube);
    set(19, "sponge", true, true, 15, 0, block_render_shape::full_cube);
    set(20, "glass", true, false, 0, 0, block_render_shape::full_cube);
    set(21, "lapis_ore", true, true, 15, 0, block_render_shape::full_cube);
    set(22, "lapis_block", true, true, 15, 0, block_render_shape::full_cube);
    set(23, "dispenser", true, true, 15, 0, block_render_shape::full_cube);
    set(24, "sandstone", true, true, 15, 0, block_render_shape::full_cube);
    set(25, "noteblock", true, true, 15, 0, block_render_shape::full_cube);
    set(26, "bed", true, false, 0, 0, block_render_shape::custom);
    set(27, "golden_rail", false, false, 0, 0, block_render_shape::custom);
    set(28, "detector_rail", false, false, 0, 0, block_render_shape::custom);
    set(29, "sticky_piston", true, false, 0, 0, block_render_shape::custom);
    set(30, "web", false, false, 1, 0, block_render_shape::cross);
    set(31, "tallgrass", false, false, 0, 0, block_render_shape::cross);
    set(32, "deadbush", false, false, 0, 0, block_render_shape::cross);
    set(33, "piston", true, false, 0, 0, block_render_shape::custom);
    set(34, "piston_head", true, false, 0, 0, block_render_shape::custom);
    set(35, "wool", true, true, 15, 0, block_render_shape::full_cube);
    set(36, "piston_extension", false, false, 0, 0, block_render_shape::custom);
    set(37, "yellow_flower", false, false, 0, 0, block_render_shape::cross);
    set(38, "red_flower", false, false, 0, 0, block_render_shape::cross);
    set(39, "brown_mushroom", false, false, 0, 1, block_render_shape::cross);
    set(40, "red_mushroom", false, false, 0, 0, block_render_shape::cross);
    set(41, "gold_block", true, true, 15, 0, block_render_shape::full_cube);
    set(42, "iron_block", true, true, 15, 0, block_render_shape::full_cube);
    set(43, "double_stone_slab", true, true, 15, 0, block_render_shape::full_cube);
    set(44, "stone_slab", true, false, 0, 0, block_render_shape::custom);
    set(45, "brick_block", true, true, 15, 0, block_render_shape::full_cube);
    set(46, "tnt", true, true, 15, 0, block_render_shape::full_cube);
    set(47, "bookshelf", true, true, 15, 0, block_render_shape::full_cube);
    set(48, "mossy_cobblestone", true, true, 15, 0, block_render_shape::full_cube);
    set(49, "obsidian", true, true, 15, 0, block_render_shape::full_cube);
    set(50, "torch", false, false, 0, 14, block_render_shape::custom);
    set(51, "fire", false, false, 0, 15, block_render_shape::custom);
    set(52, "mob_spawner", true, false, 0, 0, block_render_shape::full_cube);
    set(53, "oak_stairs", true, false, 0, 0, block_render_shape::custom);
    set(54, "chest", true, false, 0, 0, block_render_shape::custom);
    set(55, "redstone_wire", false, false, 0, 0, block_render_shape::custom);
    set(56, "diamond_ore", true, true, 15, 0, block_render_shape::full_cube);
    set(57, "diamond_block", true, true, 15, 0, block_render_shape::full_cube);
    set(58, "crafting_table", true, true, 15, 0, block_render_shape::full_cube);
    set(59, "wheat", false, false, 0, 0, block_render_shape::custom);
    set(60, "farmland", true, false, 0, 0, block_render_shape::custom);
    set(61, "furnace", true, true, 15, 0, block_render_shape::full_cube);
    set(62, "lit_furnace", true, true, 15, 13, block_render_shape::full_cube);
    set(63, "standing_sign", false, false, 0, 0, block_render_shape::custom);
    set(64, "wooden_door", true, false, 0, 0, block_render_shape::custom);
    set(65, "ladder", false, false, 0, 0, block_render_shape::custom);
    set(66, "rail", false, false, 0, 0, block_render_shape::custom);
    set(67, "stone_stairs", true, false, 0, 0, block_render_shape::custom);
    set(68, "wall_sign", false, false, 0, 0, block_render_shape::custom);
    set(69, "lever", false, false, 0, 0, block_render_shape::custom);
    set(70, "stone_pressure_plate", false, false, 0, 0, block_render_shape::custom);
    set(71, "iron_door", true, false, 0, 0, block_render_shape::custom);
    set(72, "wooden_pressure_plate", false, false, 0, 0, block_render_shape::custom);
    set(73, "redstone_ore", true, true, 15, 0, block_render_shape::full_cube);
    set(74, "lit_redstone_ore", true, true, 15, 9, block_render_shape::full_cube);
    set(75, "unlit_redstone_torch", false, false, 0, 0, block_render_shape::custom);
    set(76, "redstone_torch", false, false, 0, 7, block_render_shape::custom);
    set(77, "stone_button", false, false, 0, 0, block_render_shape::custom);
    set(78, "snow_layer", false, false, 0, 0, block_render_shape::custom);
    set(79, "ice", true, false, 3, 0, block_render_shape::full_cube);
    set(80, "snow", true, true, 15, 0, block_render_shape::full_cube);
    set(81, "cactus", true, false, 0, 0, block_render_shape::custom);
    set(82, "clay", true, true, 15, 0, block_render_shape::full_cube);
    set(83, "reeds", false, false, 0, 0, block_render_shape::cross);
    set(84, "jukebox", true, true, 15, 0, block_render_shape::full_cube);
    set(85, "fence", true, false, 0, 0, block_render_shape::custom);
    set(86, "pumpkin", true, true, 15, 0, block_render_shape::full_cube);
    set(87, "netherrack", true, true, 15, 0, block_render_shape::full_cube);
    set(88, "soul_sand", true, true, 15, 0, block_render_shape::full_cube);
    set(89, "glowstone", true, true, 15, 15, block_render_shape::full_cube);
    set(90, "portal", false, false, 0, 11, block_render_shape::custom);
    set(91, "lit_pumpkin", true, true, 15, 15, block_render_shape::full_cube);
    set(92, "cake", true, false, 0, 0, block_render_shape::custom);
    set(93, "unpowered_repeater", true, false, 0, 0, block_render_shape::custom);
    set(94, "powered_repeater", true, false, 0, 9, block_render_shape::custom);
    set(95, "locked_chest", true, false, 0, 15, block_render_shape::full_cube);
    set(96, "trapdoor", true, false, 0, 0, block_render_shape::custom);
    set(97, "monster_egg", true, true, 15, 0, block_render_shape::full_cube);
    set(98, "stonebrick", true, true, 15, 0, block_render_shape::full_cube);
    set(99, "brown_mushroom_block", true, true, 15, 0, block_render_shape::full_cube);
    set(100, "red_mushroom_block", true, true, 15, 0, block_render_shape::full_cube);
    set(101, "iron_bars", true, false, 0, 0, block_render_shape::custom);
    set(102, "glass_pane", true, false, 0, 0, block_render_shape::custom);
    set(103, "melon_block", true, true, 15, 0, block_render_shape::full_cube);
    set(104, "pumpkin_stem", false, false, 0, 0, block_render_shape::custom);
    set(105, "melon_stem", false, false, 0, 0, block_render_shape::custom);
    set(106, "vine", false, false, 0, 0, block_render_shape::custom);
    set(107, "fence_gate", true, false, 0, 0, block_render_shape::custom);
    set(108, "brick_stairs", true, false, 0, 0, block_render_shape::custom);
    set(109, "stone_brick_stairs", true, false, 0, 0, block_render_shape::custom);
    set(110, "mycelium", true, true, 15, 0, block_render_shape::full_cube);
    set(111, "waterlily", false, false, 0, 0, block_render_shape::custom);
    set(112, "nether_brick", true, true, 15, 0, block_render_shape::full_cube);
    set(113, "nether_brick_fence", true, false, 0, 0, block_render_shape::custom);
    set(114, "nether_brick_stairs", true, false, 0, 0, block_render_shape::custom);
    set(115, "nether_wart", false, false, 0, 0, block_render_shape::custom);
    set(116, "enchanting_table", true, false, 0, 0, block_render_shape::custom);
    set(117, "brewing_stand", true, false, 0, 1, block_render_shape::custom);
    set(118, "cauldron", true, false, 0, 0, block_render_shape::custom);
    set(119, "end_portal", false, false, 0, 15, block_render_shape::custom);
    set(120, "end_portal_frame", true, false, 0, 1, block_render_shape::custom);
    set(121, "end_stone", true, true, 15, 0, block_render_shape::full_cube);
    set(122, "dragon_egg", true, false, 0, 1, block_render_shape::custom);
    set(123, "redstone_lamp", true, true, 15, 0, block_render_shape::full_cube);
    set(124, "redstone_lamp_lit", true, true, 15, 15, block_render_shape::full_cube);
    return t;
}

constexpr auto vanilla_blocks = make_vanilla_blocks();

}  // namespace

const block_info& get_block_info(std::uint16_t block_id) noexcept {
    if (block_id == 0U) return air_block;
    if (block_id < vanilla_blocks.size()) {
        return vanilla_blocks[block_id];
    }
    return unknown_block;
}

bool is_valid_vanilla_block_id(std::uint16_t block_id) noexcept {
    return block_id < vanilla_blocks.size();
}

}  // namespace mc125::registries
