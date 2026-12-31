#pragma once

#include <cstddef>
#include <cstdint>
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
};

struct queued_sound {
    sound_event event{sound_event::ui_click};
    float volume{1.0F};
    float pitch{1.0F};
    std::string asset_key;
};

// Clean-room headless-safe audio dispatcher. Queues sound events with vanilla
// asset keys and volume/mute control so real backends and CI share one API.
class sound_engine {
public:
    void set_master_volume(float volume) noexcept;
    [[nodiscard]] float master_volume() const noexcept { return master_volume_; }
    void set_muted(bool muted) noexcept { muted_ = muted; }
    [[nodiscard]] bool muted() const noexcept { return muted_; }

    void play(sound_event event, float volume = 1.0F, float pitch = 1.0F);
    [[nodiscard]] std::size_t pending_count() const noexcept { return queue_.size(); }
    [[nodiscard]] std::vector<queued_sound> drain();

    [[nodiscard]] static std::string asset_key_for(sound_event event);

private:
    float master_volume_{1.0F};
    bool muted_{false};
    std::vector<queued_sound> queue_;
};

}  // namespace mc125::audio
