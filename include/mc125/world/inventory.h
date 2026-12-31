#pragma once

#include <array>
#include <cstdint>

namespace mc125::world {

struct item_stack {
    std::int16_t item_id{-1};  // -1 = empty slot (MC 1.2.5 wire convention)
    std::uint8_t count{0};
    std::int16_t damage{0};

    [[nodiscard]] bool empty() const noexcept { return item_id < 0 || count == 0U; }
    void clear() noexcept {
        item_id = -1;
        count = 0U;
        damage = 0;
    }
};

class hotbar {
public:
    static constexpr std::size_t slot_count = 9U;

    hotbar() noexcept = default;

    void select(std::size_t slot) noexcept {
        selected_ = slot % slot_count;
    }
    void scroll(int delta) noexcept {
        const int n = static_cast<int>(slot_count);
        const int next = (static_cast<int>(selected_) + delta) % n;
        selected_ = static_cast<std::size_t>((next < 0) ? (next + n) : next);
    }

    void set_slot(std::size_t slot, item_stack stack) noexcept {
        if (slot < slot_count) {
            slots_[slot] = stack;
        }
    }

    [[nodiscard]] std::size_t selected_index() const noexcept { return selected_; }
    [[nodiscard]] const item_stack& selected() const noexcept { return slots_[selected_]; }
    [[nodiscard]] const item_stack& at(std::size_t slot) const noexcept {
        return slots_[slot % slot_count];
    }

    // Adds up to stack.count into matching/empty hotbar slots (max 64 per stack).
    // Returns true if at least one item was placed.
    [[nodiscard]] bool add_item(std::int16_t item_id, std::uint8_t count = 1,
                                std::int16_t damage = 0) noexcept;

    // Decrements the selected slot by 1 if non-empty.
    [[nodiscard]] bool consume_selected() noexcept;

private:
    std::array<item_stack, slot_count> slots_{};
    std::size_t selected_{0};
};

}  // namespace mc125::world
