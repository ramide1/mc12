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
    create_world = 7,
    video_settings = 8,
    controls = 9,
    texture_packs = 10,
    language = 11,
    direct_connect = 12,
    add_server = 13,
    achievements = 14,
    statistics = 15,
};

// Clean-room UI screen navigation state machine matching vanilla MC 1.2.5 screens.
class screen_manager {
public:
    explicit screen_manager(screen_kind initial = screen_kind::title) noexcept
        : current_(initial) {}

    [[nodiscard]] screen_kind current() const noexcept { return current_; }
    [[nodiscard]] bool captures_cursor() const noexcept { return current_ == screen_kind::playing; }
    [[nodiscard]] bool is_paused() const noexcept {
        return current_ == screen_kind::paused ||
               current_ == screen_kind::options ||
               current_ == screen_kind::video_settings ||
               current_ == screen_kind::controls ||
               current_ == screen_kind::language ||
               current_ == screen_kind::achievements ||
               current_ == screen_kind::statistics;
    }

    void open_world_select() noexcept { current_ = screen_kind::world_select; }
    void open_create_world() noexcept { current_ = screen_kind::create_world; }
    void open_server_list() noexcept { current_ = screen_kind::server_list; }
    void open_direct_connect() noexcept { current_ = screen_kind::direct_connect; }
    void open_add_server() noexcept { current_ = screen_kind::add_server; }
    void open_texture_packs() noexcept { current_ = screen_kind::texture_packs; }
    void open_achievements() noexcept {
        if (current_ == screen_kind::paused) {
            current_ = screen_kind::achievements;
        }
    }
    void open_statistics() noexcept {
        if (current_ == screen_kind::paused) {
            current_ = screen_kind::statistics;
        }
    }
    void open_video_settings() noexcept {
        if (current_ == screen_kind::options) {
            current_ = screen_kind::video_settings;
        }
    }
    void open_controls() noexcept {
        if (current_ == screen_kind::options) {
            current_ = screen_kind::controls;
        }
    }
    void open_language() noexcept {
        if (current_ == screen_kind::options) {
            current_ = screen_kind::language;
        }
    }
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
        } else if (is_paused()) {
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
        switch (current_) {
            case screen_kind::options:
                current_ = return_to_;
                break;
            case screen_kind::video_settings:
            case screen_kind::controls:
            case screen_kind::language:
                current_ = screen_kind::options;
                break;
            case screen_kind::create_world:
                current_ = screen_kind::world_select;
                break;
            case screen_kind::direct_connect:
            case screen_kind::add_server:
                current_ = screen_kind::server_list;
                break;
            case screen_kind::achievements:
            case screen_kind::statistics:
                current_ = screen_kind::paused;
                break;
            case screen_kind::world_select:
            case screen_kind::server_list:
            case screen_kind::texture_packs:
                current_ = screen_kind::title;
                break;
            case screen_kind::paused:
                current_ = screen_kind::playing;
                break;
            case screen_kind::title:
            case screen_kind::playing:
            case screen_kind::dead:
                break;
        }
    }

    void return_to_title() noexcept { current_ = screen_kind::title; }

private:
    screen_kind current_{screen_kind::title};
    screen_kind return_to_{screen_kind::title};
};

}  // namespace mc125::ui
