#pragma once

#include <cstdint>

namespace mc125::ui {

enum class screen_kind : std::uint8_t {
    title = 0,
    world_select = 1,
    server_list = 2,
    playing = 3,
    paused = 4,
    options = 5,
    dead = 6,
};

// Clean-room UI screen navigation state machine for client & singleplayer.
class screen_manager {
public:
    explicit screen_manager(screen_kind initial = screen_kind::title) noexcept
        : current_(initial) {}

    [[nodiscard]] screen_kind current() const noexcept { return current_; }
    [[nodiscard]] bool captures_cursor() const noexcept { return current_ == screen_kind::playing; }
    [[nodiscard]] bool is_paused() const noexcept {
        return current_ == screen_kind::paused || current_ == screen_kind::options;
    }

    void open_world_select() noexcept { current_ = screen_kind::world_select; }
    void open_server_list() noexcept { current_ = screen_kind::server_list; }
    void enter_game() noexcept { current_ = screen_kind::playing; }
    void on_player_died() noexcept { current_ = screen_kind::dead; }

    void respawn() noexcept {
        if (current_ == screen_kind::dead) {
            current_ = screen_kind::playing;
        }
    }

    void toggle_pause() noexcept {
        if (current_ == screen_kind::playing) {
            current_ = screen_kind::paused;
        } else if (current_ == screen_kind::paused || current_ == screen_kind::options) {
            current_ = screen_kind::playing;
        }
    }

    void open_options() noexcept {
        if (current_ == screen_kind::title || current_ == screen_kind::paused) {
            return_to_ = current_;
            current_ = screen_kind::options;
        }
    }

    void back() noexcept {
        if (current_ == screen_kind::options) {
            current_ = return_to_;
        } else if (current_ == screen_kind::world_select || current_ == screen_kind::server_list) {
            current_ = screen_kind::title;
        } else if (current_ == screen_kind::paused) {
            current_ = screen_kind::playing;
        }
    }

    void return_to_title() noexcept { current_ = screen_kind::title; }

private:
    screen_kind current_{screen_kind::title};
    screen_kind return_to_{screen_kind::title};
};

}  // namespace mc125::ui
