#pragma once

#include "mc125/audio/audio_backend.h"
#include "mc125/audio/audio_decoder.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace mc125::audio {

enum class sound_event : std::uint8_t {
    block_break = 0,
    block_place = 1,
    step = 2,
    hurt = 3,
    pickup = 4,
    ui_click = 5,
    explode = 6,
    door_toggle = 7,
    chest_open = 8,
    bow_shoot = 9,
    eat = 10,
    splash = 11,
    level_up = 12,
};

enum class block_sound_material : std::uint8_t {
    stone = 0,
    grass = 1,
    dirt = 2,
    wood = 3,
    sand = 4,
    gravel = 5,
    glass = 6,
    cloth = 7,
};

struct queued_sound {
    sound_event event{sound_event::ui_click};
    float volume{1.0F};
    float pitch{1.0F};
    bool positional{false};
    float x{0.0F};
    float y{0.0F};
    float z{0.0F};
    std::string asset_key;
};

// Clean-room headless-safe audio dispatcher. Queues sound events with vanilla
// asset keys and volume/mute control, and dispatches decoded PCM buffers to an
// audio_backend (OpenAL when enabled, null_audio_backend in headless/CI).
class sound_engine {
public:
    void set_master_volume(float volume) noexcept;
    [[nodiscard]] float master_volume() const noexcept { return master_volume_; }
    void set_music_volume(float volume) noexcept;
    [[nodiscard]] float music_volume() const noexcept { return music_volume_; }
    void set_muted(bool muted) noexcept;
    [[nodiscard]] bool muted() const noexcept { return muted_; }

    void set_backend(std::shared_ptr<audio_backend> backend) noexcept;
    [[nodiscard]] std::shared_ptr<audio_backend> backend() const noexcept { return backend_; }
    void set_sound_bank(std::shared_ptr<const sound_bank> bank) noexcept { bank_ = std::move(bank); }
    [[nodiscard]] std::shared_ptr<const sound_bank> bank() const noexcept { return bank_; }

    void set_listener(float x, float y, float z, float yaw_deg, float pitch_deg) noexcept;

    void play(sound_event event, float volume = 1.0F, float pitch = 1.0F);
    void play_at(sound_event event, float x, float y, float z, float volume = 1.0F, float pitch = 1.0F);
    void play_key_at(std::string asset_key, float x, float y, float z, float volume = 1.0F, float pitch = 1.0F);

    [[nodiscard]] std::size_t pending_count() const noexcept { return queue_.size(); }
    [[nodiscard]] std::vector<queued_sound> drain();

    // Drains queued events, resolves PCM from sound_bank, and submits to backend.
    // Returns the number of sounds submitted to the backend.
    std::size_t flush();

    [[nodiscard]] static std::string asset_key_for(sound_event event);
    [[nodiscard]] static block_sound_material material_for_block(std::uint16_t block_id) noexcept;
    [[nodiscard]] static std::string block_break_key(std::uint16_t block_id);
    [[nodiscard]] static std::string block_step_key(std::uint16_t block_id);

private:
    float master_volume_{1.0F};
    float music_volume_{1.0F};
    bool muted_{false};
    std::size_t variant_cursor_{0U};
    std::shared_ptr<audio_backend> backend_;
    std::shared_ptr<const sound_bank> bank_;
    std::vector<queued_sound> queue_;
};

}  // namespace mc125::audio
