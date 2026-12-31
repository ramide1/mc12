#pragma once

#include <cmath>
#include <cstdint>
#include <string>

namespace mc125::input {

// Unified, backend-agnostic input frame fed by GLFW (keyboard/mouse)
// and SDL3 (gamepad/controller compatibility only).
struct input_state {
    float move_forward{0.0F};   // [-1, 1]
    float move_strafe{0.0F};    // [-1, 1]
    float look_yaw_delta{0.0F};
    float look_pitch_delta{0.0F};

    bool jump{false};
    bool sneak{false};
    bool sprint{false};
    bool primary_action{false};    // attack / break
    bool secondary_action{false};  // use / place
    bool toggle_crafting{false};   // E: toggle 2x2 crafting / close station
    bool craft_action{false};      // F: craft recipe from active station
    std::int8_t hotbar_slot{-1};   // 0..8 when selected this frame, -1 = unchanged
    int hotbar_scroll{0};          // wheel delta for hotbar slot cycling

    // UI / menu / chat bindings (edge-triggered per frame)
    bool toggle_pause{false};      // Escape
    bool open_chat{false};         // T
    bool chat_submit{false};       // Enter
    bool chat_backspace{false};    // Backspace
    std::string typed_chars;       // printable ASCII queued this frame
    bool ui_click{false};          // left click while cursor uncaptured
    bool ui_right_click{false};    // right click while cursor uncaptured
    bool shift_held{false};        // Shift modifier for 0x66 window clicks
    float cursor_x{0.0F};
    float cursor_y{0.0F};

    static float apply_deadzone(float axis, float deadzone = 0.15F) noexcept {
        if (std::fabs(axis) < deadzone) {
            return 0.0F;
        }
        const float sign = (axis < 0.0F) ? -1.0F : 1.0F;
        const float scaled = (std::fabs(axis) - deadzone) / (1.0F - deadzone);
        return sign * (scaled > 1.0F ? 1.0F : scaled);
    }

    static float clamp_unit(float v) noexcept {
        if (v < -1.0F) return -1.0F;
        if (v > 1.0F) return 1.0F;
        return v;
    }

    void merge_gamepad(float left_x, float left_y, float right_x, float right_y,
                       bool pad_jump, bool pad_sneak, bool pad_attack, bool pad_use) noexcept {
        move_strafe = clamp_unit(move_strafe + apply_deadzone(left_x));
        move_forward = clamp_unit(move_forward + apply_deadzone(-left_y));
        look_yaw_delta += apply_deadzone(right_x);
        look_pitch_delta += apply_deadzone(right_y);
        jump = jump || pad_jump;
        sneak = sneak || pad_sneak;
        primary_action = primary_action || pad_attack;
        secondary_action = secondary_action || pad_use;
    }
};

}  // namespace mc125::input
