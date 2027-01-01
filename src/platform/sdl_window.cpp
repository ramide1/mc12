#include "mc125/platform/sdl_window.h"

#ifdef MC125_HAVE_SDL2
#include <SDL.h>
#endif

namespace mc125::platform {

sdl_window::~sdl_window() {
    destroy();
}

bool sdl_window::create(int width, int height, const std::string& title) noexcept {
#ifdef MC125_HAVE_SDL2
    if (initialized_) {
        destroy();
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        return false;
    }

    if (const char* scale_env = std::getenv("MC125_RENDER_SCALE")) {
        render_scale_ = parse_render_scale(scale_env);
    } else {
        render_scale_ = 1.0F;
    }

    int target_w = width;
    int target_h = height;
    if (target_w <= 0 || target_h <= 0) {
        SDL_DisplayMode mode{};
        if (SDL_GetDesktopDisplayMode(0, &mode) == 0 && mode.w > 0 && mode.h > 0) {
            target_w = mode.w;
            target_h = mode.h;
        } else {
            target_w = 640;
            target_h = 480;
        }
    }

#ifdef MC125_USE_GLES
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    SDL_Window* win = SDL_CreateWindow(
        title.c_str(),
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        target_w,
        target_h,
        SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI);
    if (win == nullptr) {
        SDL_Quit();
        return false;
    }

    SDL_GLContext ctx = SDL_GL_CreateContext(win);
    if (ctx == nullptr) {
        SDL_DestroyWindow(win);
        SDL_Quit();
        return false;
    }
    SDL_GL_SetSwapInterval(1);

    int maj = 0;
    int min = 0;
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &maj);
    SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &min);
    gl_major_ = maj;
    gl_minor_ = min;

    int dw = target_w;
    int dh = target_h;
    SDL_GL_GetDrawableSize(win, &dw, &dh);
    drawable_width_ = static_cast<int>(static_cast<float>(dw) * render_scale_);
    drawable_height_ = static_cast<int>(static_cast<float>(dh) * render_scale_);

    // Open first compatible controller (PortMaster exports SDL_GAMECONTROLLERCONFIG).
    const int count = SDL_NumJoysticks();
    for (int i = 0; i < count; ++i) {
        if (SDL_IsGameController(i) == SDL_TRUE) {
            controller_ = SDL_GameControllerOpen(i);
            if (controller_ != nullptr) {
                break;
            }
        }
    }

    window_ = win;
    gl_context_ = ctx;
    initialized_ = true;
    should_close_ = false;
    focused_ = true;
    return true;
#else
    (void)width;
    (void)height;
    (void)title;
    return false;
#endif
}

void sdl_window::destroy() noexcept {
#ifdef MC125_HAVE_SDL2
    if (controller_ != nullptr) {
        SDL_GameControllerClose(static_cast<SDL_GameController*>(controller_));
        controller_ = nullptr;
    }
    if (gl_context_ != nullptr) {
        SDL_GL_DeleteContext(gl_context_);
        gl_context_ = nullptr;
    }
    if (window_ != nullptr) {
        SDL_DestroyWindow(static_cast<SDL_Window*>(window_));
        window_ = nullptr;
    }
    if (initialized_) {
        SDL_Quit();
        initialized_ = false;
    }
    gl_major_ = 0;
    gl_minor_ = 0;
    drawable_width_ = 0;
    drawable_height_ = 0;
    should_close_ = false;
#endif
}

bool sdl_window::should_close() const noexcept {
    return should_close_;
}

bool sdl_window::is_focused() const noexcept {
    return focused_;
}

void sdl_window::poll_events(input::input_state& state) noexcept {
#ifdef MC125_HAVE_SDL2
    if (!initialized_) {
        return;
    }

    SDL_Event ev{};
    while (SDL_PollEvent(&ev) != 0) {
        switch (ev.type) {
            case SDL_QUIT:
                should_close_ = true;
                break;
            case SDL_WINDOWEVENT:
                if (ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST ||
                    ev.window.event == SDL_WINDOWEVENT_MINIMIZED) {
                    focused_ = false;
                } else if (ev.window.event == SDL_WINDOWEVENT_FOCUS_GAINED ||
                           ev.window.event == SDL_WINDOWEVENT_RESTORED) {
                    focused_ = true;
                }
                break;
            case SDL_CONTROLLERDEVICEADDED:
                if (controller_ == nullptr && SDL_IsGameController(ev.cdevice.which) == SDL_TRUE) {
                    controller_ = SDL_GameControllerOpen(ev.cdevice.which);
                }
                break;
            case SDL_CONTROLLERDEVICEREMOVED:
                if (controller_ != nullptr) {
                    auto* pad = static_cast<SDL_GameController*>(controller_);
                    SDL_Joystick* joy = SDL_GameControllerGetJoystick(pad);
                    if (joy != nullptr && SDL_JoystickInstanceID(joy) == ev.cdevice.which) {
                        SDL_GameControllerClose(pad);
                        controller_ = nullptr;
                    }
                }
                break;
            case SDL_CONTROLLERBUTTONDOWN:
                // PortMaster minecraftjava-compatible edge-triggered buttons.
                switch (ev.cbutton.button) {
                    case SDL_CONTROLLER_BUTTON_START:
                        state.toggle_pause = true;
                        break;
                    case SDL_CONTROLLER_BUTTON_X:
                        state.toggle_crafting = true;
                        break;
                    case SDL_CONTROLLER_BUTTON_Y:
                        state.craft_action = true;
                        break;
                    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                        state.hotbar_scroll += 1;
                        break;
                    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                        state.hotbar_scroll -= 1;
                        break;
                    case SDL_CONTROLLER_BUTTON_A:
                        if (!cursor_captured_) {
                            state.ui_click = true;
                        }
                        break;
                    case SDL_CONTROLLER_BUTTON_B:
                        if (!cursor_captured_) {
                            state.ui_right_click = true;
                        }
                        break;
                    default:
                        break;
                }
                break;
            case SDL_KEYDOWN:
                if (ev.key.repeat == 0 && ev.key.keysym.sym == SDLK_ESCAPE) {
                    state.toggle_pause = true;
                }
                break;
            default:
                break;
        }
    }

    if (controller_ != nullptr) {
        auto* pad = static_cast<SDL_GameController*>(controller_);
        constexpr float k_inv_i16 = 1.0F / 32767.0F;
        const float lx = static_cast<float>(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX)) * k_inv_i16;
        const float ly = static_cast<float>(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY)) * k_inv_i16;
        const float rx = static_cast<float>(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTX)) * k_inv_i16;
        const float ry = static_cast<float>(SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTY)) * k_inv_i16;
        const bool pad_jump = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A) != 0;
        const bool pad_sneak = SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_BACK) != 0;
        const bool pad_attack = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000;
        const bool pad_use = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000;
        state.merge_gamepad(lx, ly, rx, ry, pad_jump, pad_sneak, pad_attack, pad_use);
    }
#else
    (void)state;
#endif
}

void sdl_window::swap_buffers() noexcept {
#ifdef MC125_HAVE_SDL2
    if (window_ != nullptr) {
        SDL_GL_SwapWindow(static_cast<SDL_Window*>(window_));
    }
#endif
}

void sdl_window::set_cursor_captured(bool captured) noexcept {
    cursor_captured_ = captured;
#ifdef MC125_HAVE_SDL2
    SDL_SetRelativeMouseMode(captured ? SDL_TRUE : SDL_FALSE);
#endif
}

}  // namespace mc125::platform
