#include "mc125/input/gamepad_sdl3.h"

#ifdef MC125_HAVE_SDL3
#include <SDL3/SDL.h>
#endif

namespace mc125::input {

sdl3_gamepad::~sdl3_gamepad() {
    shutdown();
}

bool sdl3_gamepad::init() noexcept {
#ifdef MC125_HAVE_SDL3
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        return false;
    }
    initialized_ = true;
    int count = 0;
    if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
        if (count > 0) {
            handle_ = SDL_OpenGamepad(ids[0]);
        }
        SDL_free(ids);
    }
    return true;
#else
    return false;
#endif
}

void sdl3_gamepad::shutdown() noexcept {
#ifdef MC125_HAVE_SDL3
    if (handle_) {
        SDL_CloseGamepad(static_cast<SDL_Gamepad*>(handle_));
        handle_ = nullptr;
    }
    if (initialized_) {
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
        initialized_ = false;
    }
#endif
}

void sdl3_gamepad::poll_into(input_state& state) noexcept {
#ifdef MC125_HAVE_SDL3
    if (!initialized_) return;
    SDL_UpdateGamepads();
    if (!handle_) return;
    auto* pad = static_cast<SDL_Gamepad*>(handle_);
    constexpr float inv_i16 = 1.0F / 32767.0F;
    state.merge_gamepad(
        static_cast<float>(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX)) * inv_i16,
        static_cast<float>(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY)) * inv_i16,
        static_cast<float>(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX)) * inv_i16,
        static_cast<float>(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY)) * inv_i16,
        SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH),
        SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_EAST),
        SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 16000,
        SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 16000);
#else
    (void)state;
#endif
}

}  // namespace mc125::input
