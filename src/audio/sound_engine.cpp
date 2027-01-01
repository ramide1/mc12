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

void sound_engine::set_music_volume(float volume) noexcept {
    music_volume_ = std::clamp(volume, 0.0F, 1.0F);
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


void sound_engine::play_key_at(std::string asset_key, float x, float y, float z, float volume, float pitch) {
    if (muted_ || master_volume_ <= 0.0F || asset_key.empty()) {
        return;
    }
    const float effective_vol = std::clamp(volume, 0.0F, 1.0F) * master_volume_;
    if (effective_vol <= 0.0F) {
        return;
    }
    queued_sound qs;
    qs.event = sound_event::block_break;
    qs.volume = effective_vol;
    qs.pitch = std::clamp(pitch, 0.5F, 2.0F);
    qs.positional = true;
    qs.x = x;
    qs.y = y;
    qs.z = z;
    qs.asset_key = std::move(asset_key);
    queue_.push_back(std::move(qs));
}

block_sound_material sound_engine::material_for_block(std::uint16_t block_id) noexcept {
    switch (block_id) {
        case 2U: case 6U: case 18U: case 31U: case 32U: case 37U: case 38U:
        case 39U: case 40U: case 59U: case 81U: case 83U: case 86U: case 91U:
        case 99U: case 100U: case 103U: case 104U: case 105U: case 106U: case 111U:
        case 115U:
            return block_sound_material::grass;
        case 3U: case 60U: case 110U:
            return block_sound_material::dirt;
        case 5U: case 17U: case 25U: case 26U: case 47U: case 50U: case 53U:
        case 54U: case 58U: case 63U: case 64U: case 68U: case 69U: case 72U:
        case 75U: case 76U: case 84U: case 85U: case 96U: case 107U:
            return block_sound_material::wood;
        case 12U: case 88U:
            return block_sound_material::sand;
        case 13U:
            return block_sound_material::gravel;
        case 20U: case 79U: case 89U: case 102U: case 123U: case 124U:
            return block_sound_material::glass;
        case 35U: case 78U: case 80U: case 92U:
            return block_sound_material::cloth;
        default:
            return block_sound_material::stone;
    }
}

std::string sound_engine::block_break_key(std::uint16_t block_id) {
    switch (material_for_block(block_id)) {
        case block_sound_material::grass: return "dig.grass";
        case block_sound_material::dirt: return "dig.gravel";
        case block_sound_material::wood: return "dig.wood";
        case block_sound_material::sand: return "dig.sand";
        case block_sound_material::gravel: return "dig.gravel";
        case block_sound_material::glass: return "random.glass";
        case block_sound_material::cloth: return "dig.cloth";
        case block_sound_material::stone: return "dig.stone";
    }
    return "dig.stone";
}

std::string sound_engine::block_step_key(std::uint16_t block_id) {
    switch (material_for_block(block_id)) {
        case block_sound_material::grass: return "step.grass";
        case block_sound_material::dirt: return "step.gravel";
        case block_sound_material::wood: return "step.wood";
        case block_sound_material::sand: return "step.sand";
        case block_sound_material::gravel: return "step.gravel";
        case block_sound_material::glass: return "step.stone";
        case block_sound_material::cloth: return "step.cloth";
        case block_sound_material::stone: return "step.stone";
    }
    return "step.stone";
}

}  // namespace mc125::audio
