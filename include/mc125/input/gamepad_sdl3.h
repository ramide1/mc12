#pragma once

#include "mc125/input/input_state.h"

namespace mc125::input {

// SDL3 is used strictly for gamepad/controller compatibility.
class sdl3_gamepad {
public:
    sdl3_gamepad() = default;
    ~sdl3_gamepad();

    sdl3_gamepad(const sdl3_gamepad&) = delete;
    sdl3_gamepad& operator=(const sdl3_gamepad&) = delete;

    [[nodiscard]] bool init() noexcept;
    void shutdown() noexcept;
    [[nodiscard]] bool is_available() const noexcept { return initialized_; }
    void poll_into(input_state& state) noexcept;

private:
    bool initialized_{false};
    void* handle_{nullptr};
};

}  // namespace mc125::input
