#include "mc125/world/tools.h"

namespace mc125::world {

std::int16_t tool_max_durability(std::int16_t item_id) noexcept {
    switch (item_id) {
        // Wood tools/sword
        case 268: case 269: case 270: case 271: case 290: return 59;
        // Stone tools/sword
        case 272: case 273: case 274: case 275: case 291: return 131;
        // Iron tools/sword
        case 256: case 257: case 258: case 267: case 292: return 250;
        // Diamond tools/sword
        case 276: case 277: case 278: case 279: case 293: return 1561;
        // Gold tools/sword
        case 283: case 284: case 285: case 286: case 294: return 32;
        case 359: return 238;  // shears
        case 259: return 64;   // flint and steel
        case 261: return 384;  // bow
        default: return 0;
    }
}

float tool_mining_speed(std::int16_t held_item_id, std::uint16_t block_id) noexcept {
    const bool is_stone_like = (block_id == 1U || block_id == 4U || block_id == 14U ||
                                block_id == 15U || block_id == 16U || block_id == 21U ||
                                block_id == 49U || block_id == 56U || block_id == 73U ||
                                block_id == 74U || block_id == 87U || block_id == 121U);
    if (is_stone_like) {
        if (held_item_id == 270) return 2.0F;   // wooden pickaxe
        if (held_item_id == 274) return 4.0F;   // stone pickaxe
        if (held_item_id == 257) return 6.0F;   // iron pickaxe
        if (held_item_id == 278) return 8.0F;   // diamond pickaxe
        if (held_item_id == 285) return 12.0F;  // gold pickaxe
    }
    const bool is_dirt_like = (block_id == 2U || block_id == 3U || block_id == 12U || block_id == 13U);
    if (is_dirt_like) {
        if (held_item_id == 269) return 2.0F;
        if (held_item_id == 273) return 4.0F;
        if (held_item_id == 256) return 6.0F;
        if (held_item_id == 277) return 8.0F;
        if (held_item_id == 284) return 12.0F;
    }
    const bool is_wood_like = (block_id == 5U || block_id == 17U || block_id == 47U ||
                               block_id == 53U || block_id == 54U || block_id == 58U ||
                               block_id == 64U || block_id == 85U);
    if (is_wood_like) {
        if (held_item_id == 271) return 2.0F;
        if (held_item_id == 275) return 4.0F;
        if (held_item_id == 258) return 6.0F;
        if (held_item_id == 279) return 8.0F;
        if (held_item_id == 286) return 12.0F;
    }
    return 1.0F;
}

float block_hardness(std::uint16_t block_id) noexcept {
    switch (block_id) {
        case 0: return 0.0F;
        case 7: case 120: return -1.0F;  // bedrock, end portal frame
        case 6: case 31: case 32: case 37: case 38: case 39: case 40:
        case 50: case 51: case 55: case 59: case 69: case 75: case 76:
        case 83: case 93: case 94: case 104: case 105: case 106: case 111:
            return 0.0F;  // instant break plants/torches/redstone
        case 18: case 78: return 0.2F;  // leaves, snow layer
        case 20: case 89: case 102: return 0.3F;  // glass, glowstone, glass pane
        case 3: case 12: case 13: case 82: case 87: case 88: return 0.5F;  // dirt, sand, gravel, clay, netherrack, soulsand
        case 2: case 80: return 0.6F;  // grass, snow block
        case 35: return 0.8F;  // wool
        case 1: return 1.5F;   // stone
        case 4: case 5: case 17: case 43: case 44: case 45: case 48:
        case 53: case 67: case 85: case 98: case 108: case 109: case 112:
        case 113: case 114:
            return 2.0F;  // cobble, planks, logs, slabs, bricks, fences
        case 54: case 58: return 2.5F;  // chest, workbench
        case 14: case 15: case 16: case 21: case 22: case 41: case 56:
        case 73: case 74: case 96: case 121:
            return 3.0F;  // ores, gold/lapis blocks, trapdoor, endstone
        case 61: case 62: return 3.5F;  // furnace
        case 42: case 57: case 71: return 5.0F;  // iron/diamond block, iron door
        case 49: return 50.0F;  // obsidian
        case 8: case 9: case 10: case 11: return -1.0F;  // fluids
        default: return 1.0F;
    }
}

bool can_tool_harvest_block(std::int16_t held_item_id, std::uint16_t block_id) noexcept {
    const auto pick_tier = [](std::int16_t id) noexcept -> int {
        if (id == 270 || id == 285) return 1;  // wood, gold
        if (id == 274) return 2;               // stone
        if (id == 257) return 3;               // iron
        if (id == 278) return 4;               // diamond
        return 0;
    };
    const int tier = pick_tier(held_item_id);
    switch (block_id) {
        case 49: return tier >= 4;  // obsidian requires diamond
        case 14: case 41: case 56: case 57: case 73: case 74:
            return tier >= 3;  // gold, diamond, redstone require iron+
        case 15: case 21: case 22: case 42:
            return tier >= 2;  // iron, lapis require stone+
        case 1: case 4: case 16: case 24: case 43: case 44: case 45:
        case 48: case 61: case 62: case 67: case 71: case 87: case 98:
        case 108: case 109: case 112: case 113: case 114: case 121:
            return tier >= 1;  // stone-tier blocks require any pickaxe
        default:
            return true;
    }
}

float mining_break_seconds(std::uint16_t block_id, std::int16_t held_item_id,
                           int efficiency_level) noexcept {
    const float h = block_hardness(block_id);
    if (h < 0.0F) return -1.0F;
    if (h == 0.0F) return 0.0F;
    const bool harvestable = can_tool_harvest_block(held_item_id, block_id);
    float speed = tool_mining_speed(held_item_id, block_id);
    if (speed > 1.0F && efficiency_level > 0) {
        speed += static_cast<float>(efficiency_level * efficiency_level + 1);
    }
    return (h * (harvestable ? 1.5F : 5.0F)) / (speed > 0.0F ? speed : 1.0F);
}

int mining_crack_stage(float progress) noexcept {
    if (progress <= 0.0F) return -1;
    if (progress >= 1.0F) return 9;
    return static_cast<int>(progress * 10.0F);
}

bool apply_tool_damage(item_stack& stack, std::int16_t amount) noexcept {
    const auto max_dur = tool_max_durability(stack.item_id);
    if (max_dur <= 0 || amount <= 0 || stack.empty()) {
        return false;
    }
    stack.damage = static_cast<std::int16_t>(stack.damage + amount);
    if (stack.damage > max_dur) {
        stack.clear();
        return true;
    }
    return false;
}

}  // namespace mc125::world
