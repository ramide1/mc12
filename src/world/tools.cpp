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
