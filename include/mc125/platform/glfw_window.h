#pragma once

#include "mc125/input/input_state.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mc125::platform {

// GLFW is used for windowing, OpenGL graphics context, and keyboard/mouse input.
// Minimum OpenGL version is 1.0 (fixed-function fallback); prefers 4.x or 3.x when available.
class glfw_window {
public:
    glfw_window() = default;
    ~glfw_window();

    glfw_window(const glfw_window&) = delete;
    glfw_window& operator=(const glfw_window&) = delete;

    [[nodiscard]] bool create(int width, int height, const std::string& title) noexcept;
    void destroy() noexcept;
    [[nodiscard]] bool should_close() const noexcept;
    [[nodiscard]] bool is_focused() const noexcept;
    void poll_events(input::input_state& state) noexcept;
    void swap_buffers() noexcept;
    void set_cursor_captured(bool captured) noexcept;

    [[nodiscard]] int gl_major() const noexcept { return gl_major_; }
    [[nodiscard]] int gl_minor() const noexcept { return gl_minor_; }
    [[nodiscard]] bool is_modern_gl() const noexcept { return gl_major_ >= 3; }

    // Vulkan surface creation helpers (clean no-ops when GLFW or Vulkan is disabled).
    [[nodiscard]] static std::vector<const char*> required_vulkan_instance_extensions() noexcept;
    [[nodiscard]] bool create_vulkan_surface(void* vk_instance, void** out_surface) const noexcept;

private:
    void* window_{nullptr};
    bool initialized_{false};
    int gl_major_{0};
    int gl_minor_{0};
    int pending_scroll_{0};
    bool cursor_captured_{false};
    bool has_last_cursor_{false};
    double last_cursor_x_{0.0};
    double last_cursor_y_{0.0};
    double pending_look_dx_{0.0};
    double pending_look_dy_{0.0};
    bool pending_toggle_pause_{false};
    bool pending_open_chat_{false};
    bool pending_chat_submit_{false};
    bool pending_chat_backspace_{false};
    bool pending_ui_click_{false};
    bool pending_ui_right_click_{false};
    std::string pending_chars_;
};

}  // namespace mc125::platform
