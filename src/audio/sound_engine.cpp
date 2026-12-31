#include "mc125/audio/sound_engine.h"

#include <algorithm>
#include <utility>

namespace mc125::audio {

void sound_engine::set_master_volume(float volume) noexcept {
    master_volume_ = std::clamp(volume, 0.0F, 1.0F);
    if (backend_ != nullptr) {
        backend_->set_master_volume(muted_ ? 0.0F : master_volume_);
    }
}

void sound_engine::set_muted(bool muted) noexcept {
    muted_ = muted;
    if (backend_ != nullptr) {
        backend_->set_master_volume(muted_ ? 0.0F : master_volume_);
    }
}

void sound_engine::set_backend(std::shared_ptr<audio_backend> backend) noexcept {
    backend_ = std::move(backend);
    if (backend_ != nullptr) {
        backend_->set_master_volume(muted_ ? 0.0F : master_volume_);
    }
}

void sound_engine::set_listener(float x, float y, float z, float yaw_deg, float pitch_deg) noexcept {
    if (backend_ != nullptr) {
        backend_->set_listener(x, y, z, yaw_deg, pitch_deg);
    }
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

void sound_engine::play_at(sound_event event, float x, float y, float z, float volume, float pitch) {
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
    qs.positional = true;
    qs.x = x;
    qs.y = y;
    qs.z = z;
    qs.asset_key = asset_key_for(event);
    queue_.push_back(std::move(qs));
}

std::vector<queued_sound> sound_engine::drain() {
    std::vector<queued_sound> out;
    out.swap(queue_);
    return out;
}

std::size_t sound_engine::flush() {
    const auto events = drain();
    if (backend_ == nullptr || !backend_->is_open() || bank_ == nullptr) {
        return 0U;
    }
    std::size_t submitted = 0U;
    for (const auto& qs : events) {
        const pcm_buffer* pcm = bank_->find(qs.asset_key, variant_cursor_++);
        if (pcm == nullptr) {
            continue;
        }
        if (backend_->play_pcm(*pcm, qs.volume, qs.pitch, qs.positional, qs.x, qs.y, qs.z)) {
            ++submitted;
        }
    }
    return submitted;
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
        case sound_event::door_toggle:
            return "random.door_open";
        case sound_event::chest_open:
            return "random.chestopen";
        case sound_event::bow_shoot:
            return "random.bow";
        case sound_event::eat:
            return "random.eat";
        case sound_event::splash:
            return "liquid.splash";
        case sound_event::level_up:
            return "random.levelup";
    }
    return "random.click";
}

}  // namespace mc125::audio
