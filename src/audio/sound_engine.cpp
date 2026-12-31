#include "mc125/audio/sound_engine.h"

#include <algorithm>
#include <utility>

namespace mc125::audio {

void sound_engine::set_master_volume(float volume) noexcept {
    master_volume_ = std::clamp(volume, 0.0F, 1.0F);
}

void sound_engine::play(sound_event event, float volume, float pitch) {
    if (muted_ || master_volume_ <= 0.0F) {
        return;
    }
    const float effective_vol = std::clamp(volume, 0.0F, 1.0F) * master_volume_;
    if (effective_vol <= 0.0F) {
        return;
    }
    queued_sound qs;
    qs.event = event;
    qs.volume = effective_vol;
    qs.pitch = std::clamp(pitch, 0.5F, 2.0F);
    qs.asset_key = asset_key_for(event);
    queue_.push_back(std::move(qs));
}

std::vector<queued_sound> sound_engine::drain() {
    std::vector<queued_sound> out;
    out.swap(queue_);
    return out;
}

std::string sound_engine::asset_key_for(sound_event event) {
    switch (event) {
        case sound_event::block_break:
            return "dig.stone";
        case sound_event::block_place:
            return "step.stone";
        case sound_event::step:
            return "step.grass";
        case sound_event::hurt:
            return "damage.hit";
        case sound_event::pickup:
            return "random.pop";
        case sound_event::ui_click:
            return "random.click";
        case sound_event::explode:
            return "random.explode";
    }
    return "random.click";
}

}  // namespace mc125::audio
