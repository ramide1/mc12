#include "mc125/platform/glfw_window.h"

#ifdef MC125_HAVE_VULKAN
#define GLFW_INCLUDE_VULKAN
#endif
#ifdef MC125_HAVE_GLFW
#include <GLFW/glfw3.h>
#endif

namespace mc125::platform {

glfw_window::~glfw_window() {
    destroy();
}

bool glfw_window::create(int width, int height, const std::string& title) noexcept {
#ifdef MC125_HAVE_GLFW
    if (!glfwInit()) {
        return false;
    }
    initialized_ = true;

    struct gl_attempt {
        int major;
        int minor;
        int profile;
    };
    // Try OpenGL 4.x -> 3.x Core -> 3.0 -> 2.x -> 1.x -> 1.0 compatibility
    constexpr gl_attempt attempts[] = {
        {4, 6, GLFW_OPENGL_CORE_PROFILE},
        {4, 1, GLFW_OPENGL_CORE_PROFILE},
        {3, 3, GLFW_OPENGL_CORE_PROFILE},
        {3, 0, GLFW_OPENGL_ANY_PROFILE},
        {2, 1, GLFW_OPENGL_ANY_PROFILE},
        {2, 0, GLFW_OPENGL_ANY_PROFILE},
        {1, 5, GLFW_OPENGL_ANY_PROFILE},
        {1, 4, GLFW_OPENGL_ANY_PROFILE},
        {1, 2, GLFW_OPENGL_ANY_PROFILE},
        {1, 1, GLFW_OPENGL_ANY_PROFILE},
        {1, 0, GLFW_OPENGL_ANY_PROFILE},
    };

    GLFWwindow* win = nullptr;
    for (const auto& a : attempts) {
        glfwDefaultWindowHints();
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, a.major);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, a.minor);
        glfwWindowHint(GLFW_OPENGL_PROFILE, a.profile);
        win = glfwCreateWindow(width, height, title.c_str(), nullptr, nullptr);
        if (win) {
            gl_major_ = a.major;
            gl_minor_ = a.minor;
            break;
        }
    }

    if (!win) {
        destroy();
        return false;
    }
    window_ = win;
    glfwSetWindowUserPointer(win, this);
    glfwSetScrollCallback(win, [](GLFWwindow* w, double /*xoff*/, double yoff) {
        auto* self = static_cast<glfw_window*>(glfwGetWindowUserPointer(w));
        if (!self) return;
        if (yoff > 0.0) {
            self->pending_scroll_ -= 1;
        } else if (yoff < 0.0) {
            self->pending_scroll_ += 1;
        }
    });
    glfwSetCursorPosCallback(win, [](GLFWwindow* w, double xpos, double ypos) {
        auto* self = static_cast<glfw_window*>(glfwGetWindowUserPointer(w));
        if (!self) return;
        self->last_cursor_x_ = xpos;
        self->last_cursor_y_ = ypos;
        if (!self->cursor_captured_) {
            self->has_last_cursor_ = false;
            return;
        }
        if (!self->has_last_cursor_) {
            self->last_cursor_x_ = xpos;
            self->last_cursor_y_ = ypos;
            self->has_last_cursor_ = true;
            return;
        }
        self->pending_look_dx_ += xpos - self->last_cursor_x_;
        self->pending_look_dy_ += ypos - self->last_cursor_y_;
        self->last_cursor_x_ = xpos;
        self->last_cursor_y_ = ypos;
    });
    glfwSetCharCallback(win, [](GLFWwindow* w, unsigned int codepoint) {
        auto* self = static_cast<glfw_window*>(glfwGetWindowUserPointer(w));
        if (!self) return;
        if (codepoint >= 32U && codepoint <= 126U && self->pending_chars_.size() < 64U) {
            self->pending_chars_.push_back(static_cast<char>(codepoint));
        }
    });
    glfwSetKeyCallback(win, [](GLFWwindow* w, int key, int /*scancode*/, int action, int /*mods*/) {
        auto* self = static_cast<glfw_window*>(glfwGetWindowUserPointer(w));
        if (!self || (action != GLFW_PRESS && action != GLFW_REPEAT)) return;
        if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
            self->pending_toggle_pause_ = true;
        } else if (key == GLFW_KEY_T && action == GLFW_PRESS) {
            self->pending_open_chat_ = true;
        } else if (key == GLFW_KEY_ENTER && action == GLFW_PRESS) {
            self->pending_chat_submit_ = true;
        } else if (key == GLFW_KEY_BACKSPACE) {
            self->pending_chat_backspace_ = true;
        }
    });
    glfwSetMouseButtonCallback(win, [](GLFWwindow* w, int button, int action, int /*mods*/) {
        auto* self = static_cast<glfw_window*>(glfwGetWindowUserPointer(w));
        if (!self || action != GLFW_PRESS || self->cursor_captured_) return;
        if (button == GLFW_MOUSE_BUTTON_LEFT) {
            self->pending_ui_click_ = true;
        } else if (button == GLFW_MOUSE_BUTTON_RIGHT) {
            self->pending_ui_right_click_ = true;
        }
    });
    if (glfwRawMouseMotionSupported()) {
        glfwSetInputMode(win, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    }
    glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    cursor_captured_ = true;
    has_last_cursor_ = false;
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);
    return true;
#else
    (void)width;
    (void)height;
    (void)title;
    return false;
#endif
}

void glfw_window::destroy() noexcept {
#ifdef MC125_HAVE_GLFW
    if (window_) {
        glfwDestroyWindow(static_cast<GLFWwindow*>(window_));
        window_ = nullptr;
    }
    if (initialized_) {
        glfwTerminate();
        initialized_ = false;
    }
#endif
    gl_major_ = 0;
    gl_minor_ = 0;
    pending_scroll_ = 0;
    cursor_captured_ = false;
    has_last_cursor_ = false;
    last_cursor_x_ = 0.0;
    last_cursor_y_ = 0.0;
    pending_look_dx_ = 0.0;
    pending_look_dy_ = 0.0;
    pending_toggle_pause_ = false;
    pending_open_chat_ = false;
    pending_chat_submit_ = false;
    pending_chat_backspace_ = false;
    pending_ui_click_ = false;
    pending_ui_right_click_ = false;
    pending_chars_.clear();
}

bool glfw_window::should_close() const noexcept {
#ifdef MC125_HAVE_GLFW
    if (!window_) return true;
    return glfwWindowShouldClose(static_cast<GLFWwindow*>(window_)) != 0;
#else
    return true;
#endif
}

void glfw_window::poll_events(input::input_state& state) noexcept {
#ifdef MC125_HAVE_GLFW
    glfwPollEvents();
    if (!window_) return;
    auto* win = static_cast<GLFWwindow*>(window_);
    state.move_forward =
        (glfwGetKey(win, GLFW_KEY_W) == GLFW_PRESS ? 1.0F : 0.0F) -
        (glfwGetKey(win, GLFW_KEY_S) == GLFW_PRESS ? 1.0F : 0.0F);
    state.move_strafe =
        (glfwGetKey(win, GLFW_KEY_D) == GLFW_PRESS ? 1.0F : 0.0F) -
        (glfwGetKey(win, GLFW_KEY_A) == GLFW_PRESS ? 1.0F : 0.0F);
    state.jump = glfwGetKey(win, GLFW_KEY_SPACE) == GLFW_PRESS;
    state.sneak = glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;
    state.sprint = glfwGetKey(win, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS;
    state.primary_action = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    state.secondary_action = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
    state.toggle_crafting = glfwGetKey(win, GLFW_KEY_E) == GLFW_PRESS;
    state.craft_action = glfwGetKey(win, GLFW_KEY_F) == GLFW_PRESS;
    state.hotbar_slot = -1;
    for (int i = 0; i < 9; ++i) {
        if (glfwGetKey(win, GLFW_KEY_1 + i) == GLFW_PRESS) {
            state.hotbar_slot = static_cast<std::int8_t>(i);
            break;
        }
    }
    state.hotbar_scroll = pending_scroll_;
    pending_scroll_ = 0;
    if (glfwGetKey(win, GLFW_KEY_ESCAPE) == GLFW_PRESS && cursor_captured_) {
        glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        cursor_captured_ = false;
        has_last_cursor_ = false;
    }
    constexpr double mouse_sensitivity = 0.02;
    state.look_yaw_delta += static_cast<float>(pending_look_dx_ * mouse_sensitivity);
    state.look_pitch_delta += static_cast<float>(-pending_look_dy_ * mouse_sensitivity);
    pending_look_dx_ = 0.0;
    pending_look_dy_ = 0.0;
    state.toggle_pause = pending_toggle_pause_;
    state.open_chat = pending_open_chat_;
    state.chat_submit = pending_chat_submit_;
    state.chat_backspace = pending_chat_backspace_;
    state.ui_click = pending_ui_click_;
    state.ui_right_click = pending_ui_right_click_;
    state.shift_held = (glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                        glfwGetKey(win, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);
    state.cursor_x = static_cast<float>(last_cursor_x_);
    state.cursor_y = static_cast<float>(last_cursor_y_);
    state.typed_chars = std::move(pending_chars_);
    pending_chars_.clear();
    pending_toggle_pause_ = false;
    pending_open_chat_ = false;
    pending_chat_submit_ = false;
    pending_chat_backspace_ = false;
    pending_ui_click_ = false;
    pending_ui_right_click_ = false;
#else
    (void)state;
#endif
}

void glfw_window::swap_buffers() noexcept {
#ifdef MC125_HAVE_GLFW
    if (window_) {
        glfwSwapBuffers(static_cast<GLFWwindow*>(window_));
    }
#endif
}

bool glfw_window::is_focused() const noexcept {
#ifdef MC125_HAVE_GLFW
    if (!window_) {
        return false;
    }
    auto* win = static_cast<GLFWwindow*>(window_);
    return glfwGetWindowAttrib(win, GLFW_FOCUSED) != 0 &&
           glfwGetWindowAttrib(win, GLFW_ICONIFIED) == 0;
#else
    return true;
#endif
}

void glfw_window::set_cursor_captured(bool captured) noexcept {
    if (cursor_captured_ == captured) {
        return;
    }
    cursor_captured_ = captured;
    has_last_cursor_ = false;
#ifdef MC125_HAVE_GLFW
    if (window_) {
        glfwSetInputMode(static_cast<GLFWwindow*>(window_), GLFW_CURSOR,
                         captured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    }
#endif
}

std::vector<const char*> glfw_window::required_vulkan_instance_extensions() noexcept {
    std::vector<const char*> exts;
#if defined(MC125_HAVE_GLFW) && defined(MC125_HAVE_VULKAN)
    std::uint32_t count = 0U;
    const char** raw = glfwGetRequiredInstanceExtensions(&count);
    if (raw != nullptr) {
        exts.assign(raw, raw + count);
    }
#endif
    return exts;
}

bool glfw_window::create_vulkan_surface(void* vk_instance, void** out_surface) const noexcept {
#if defined(MC125_HAVE_GLFW) && defined(MC125_HAVE_VULKAN)
    if (window_ == nullptr || vk_instance == nullptr || out_surface == nullptr) {
        return false;
    }
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    const VkResult res = glfwCreateWindowSurface(
        static_cast<VkInstance>(vk_instance),
        static_cast<GLFWwindow*>(window_),
        nullptr,
        &surface);
    if (res != VK_SUCCESS || surface == VK_NULL_HANDLE) {
        return false;
    }
    *out_surface = reinterpret_cast<void*>(surface);
    return true;
#else
    (void)vk_instance;
    (void)out_surface;
    return false;
#endif
}

}  // namespace mc125::platform
