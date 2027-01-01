#pragma once

#include "mc125/input/input_state.h"

#include <cstdlib>
#include <string>
#include <string_view>

namespace mc125::platform {

// Clamps MC125_RENDER_SCALE env value to [0.5, 1.0]; returns 1.0 on invalid input.
[[nodiscard]] inline float parse_render_scale(std::string_view raw) noexcept {
    if (raw.empty()) {
        return 1.0F;
    }
    const std::string copy(raw);
    char* end = nullptr;
    const float value = std::strtof(copy.c_str(), &end);
    if (end == copy.c_str() || *end != '\0') {
        return 1.0F;
    }
    if (value < 0.5F) {
        return 0.5F;
    }
    if (value > 1.0F) {
        return 1.0F;
    }
    return value;
}

// SDL2 windowing + KMSDRM/EGL + native SDL_GameController backend for PortMaster/R36S.
// Compiled as a clean no-op stub when MC125_HAVE_SDL2 is not defined.
class sdl_window {
public:
    sdl_window() = default;
    ~sdl_window();

    sdl_window(const sdl_window&) = delete;
    sdl_window& operator=(const sdl_window&) = delete;

    // Passing width <= 0 or height <= 0 selects the panel's native desktop display mode.
    [[nodiscard]] bool create(int width, int height, const std::string& title) noexcept;
    void destroy() noexcept;
    [[nodiscard]] bool should_close() const noexcept;
    [[nodiscard]] bool is_focused() const noexcept;
    void poll_events(input::input_state& state) noexcept;
    void swap_buffers() noexcept;
    void set_cursor_captured(bool captured) noexcept;

    [[nodiscard]] int gl_major() const noexcept { return gl_major_; }
    [[nodiscard]] int gl_minor() const noexcept { return gl_minor_; }
    [[nodiscard]] int drawable_width() const noexcept { return drawable_width_; }
    [[nodiscard]] int drawable_height() const noexcept { return drawable_height_; }
    [[nodiscard]] float render_scale() const noexcept { return render_scale_; }
    [[nodiscard]] bool is_modern_gl() const noexcept { return gl_major_ >= 3; }
#ifdef MC125_HAVE_SDL2
    [[nodiscard]] bool has_controller() const noexcept { return controller_ != nullptr; }
#else
    [[nodiscard]] bool has_controller() const noexcept { return false; }
#endif

private:
#ifdef MC125_HAVE_SDL2
    void* window_{nullptr};
    void* gl_context_{nullptr};
    void* controller_{nullptr};
    bool initialized_{false};
#endif
    bool should_close_{false};
    bool focused_{true};
    bool cursor_captured_{false};
    int gl_major_{0};
    int gl_minor_{0};
    int drawable_width_{0};
    int drawable_height_{0};
    float render_scale_{1.0F};
};

}  // namespace mc125::platform
