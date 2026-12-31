#include "mc125/platform/glfw_window.h"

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
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    auto* win = glfwCreateWindow(width, height, title.c_str(), nullptr, nullptr);
    if (!win) {
        destroy();
        return false;
    }
    window_ = win;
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

}  // namespace mc125::platform
