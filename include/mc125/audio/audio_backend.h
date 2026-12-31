#pragma once

#include "mc125/audio/audio_decoder.h"

#include <cstddef>
#include <memory>

namespace mc125::audio {

// Abstract audio output device backend. Implementations must be safe to
// destroy cleanly and ignore calls when not open.
class audio_backend {
public:
    virtual ~audio_backend() = default;

    [[nodiscard]] virtual bool is_open() const noexcept = 0;
    virtual void set_master_volume(float volume) noexcept = 0;
    virtual void set_listener(float x, float y, float z, float yaw_deg, float pitch_deg) noexcept = 0;
    virtual bool play_pcm(const pcm_buffer& pcm, float volume, float pitch,
                          bool positional, float x, float y, float z) = 0;
    virtual void stop_all() noexcept = 0;
};

// Headless-safe backend used on CI and servers without an audio device.
class null_audio_backend final : public audio_backend {
public:
    [[nodiscard]] bool is_open() const noexcept override { return true; }
    void set_master_volume(float volume) noexcept override { master_volume_ = volume; }
    void set_listener(float x, float y, float z, float yaw_deg, float pitch_deg) noexcept override {
        listener_x_ = x;
        listener_y_ = y;
        listener_z_ = z;
        listener_yaw_ = yaw_deg;
        listener_pitch_ = pitch_deg;
    }
    bool play_pcm(const pcm_buffer& pcm, float volume, float pitch,
                  bool positional, float x, float y, float z) override;
    void stop_all() noexcept override { active_ = 0U; }

    [[nodiscard]] std::size_t played_count() const noexcept { return played_count_; }
    [[nodiscard]] float master_volume() const noexcept { return master_volume_; }
    [[nodiscard]] float last_volume() const noexcept { return last_volume_; }
    [[nodiscard]] float last_pitch() const noexcept { return last_pitch_; }
    [[nodiscard]] bool last_positional() const noexcept { return last_positional_; }
    [[nodiscard]] float last_x() const noexcept { return last_x_; }
    [[nodiscard]] float last_y() const noexcept { return last_y_; }
    [[nodiscard]] float last_z() const noexcept { return last_z_; }
    [[nodiscard]] float listener_x() const noexcept { return listener_x_; }
    [[nodiscard]] float listener_y() const noexcept { return listener_y_; }
    [[nodiscard]] float listener_z() const noexcept { return listener_z_; }
    [[nodiscard]] float listener_yaw() const noexcept { return listener_yaw_; }
    [[nodiscard]] float listener_pitch() const noexcept { return listener_pitch_; }

private:
    float master_volume_{1.0F};
    float listener_x_{0.0F};
    float listener_y_{0.0F};
    float listener_z_{0.0F};
    float listener_yaw_{0.0F};
    float listener_pitch_{0.0F};
    std::size_t played_count_{0U};
    std::size_t active_{0U};
    float last_volume_{0.0F};
    float last_pitch_{1.0F};
    bool last_positional_{false};
    float last_x_{0.0F};
    float last_y_{0.0F};
    float last_z_{0.0F};
};

// Returns OpenAL backend when compiled with MC125_HAVE_OPENAL and an audio
// device opens successfully; otherwise falls back to null_audio_backend.
[[nodiscard]] std::shared_ptr<audio_backend> create_default_audio_backend();

}  // namespace mc125::audio
