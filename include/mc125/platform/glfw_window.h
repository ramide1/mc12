#pragma once

#include "mc125/input/input_state.h"

#include <cstdint>
#include <string>

namespace mc125::platform {

// GLFW is used for windowing, OpenGL graphics context, and keyboard/mouse input.
class glfw_window {
public:
    glfw_window() = default;
    ~glfw_window();

    glfw_window(const glfw_window&) = delete;
    glfw_window& operator=(const glfw_window&) = delete;

    [[nodiscard]] bool create(int width, int height, const std::string& title) noexcept;
    void destroy() noexcept;
    [[nodiscard]] bool should_close() const noexcept;
    void poll_events(input::input_state& state) noexcept;
    void swap_buffers() noexcept;

private:
    void* window_{nullptr};
    bool initialized_{false};
};

}  // namespace mc125::platform
