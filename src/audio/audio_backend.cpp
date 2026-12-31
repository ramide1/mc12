#include "mc125/audio/audio_backend.h"

#include <algorithm>
#include <cmath>
#include <vector>

#ifdef MC125_HAVE_OPENAL
#include <AL/al.h>
#include <AL/alc.h>
#endif

namespace mc125::audio {

bool null_audio_backend::play_pcm(const pcm_buffer& pcm, float volume, float pitch,
                                  bool positional, float x, float y, float z) {
    if (pcm.empty()) {
        return false;
    }
    ++played_count_;
    ++active_;
    last_volume_ = std::clamp(volume, 0.0F, 1.0F);
    last_pitch_ = std::clamp(pitch, 0.5F, 2.0F);
    last_positional_ = positional;
    last_x_ = x;
    last_y_ = y;
    last_z_ = z;
    return true;
}

#ifdef MC125_HAVE_OPENAL
namespace {

constexpr float k_deg_to_rad = 3.14159265358979323846F / 180.0F;
constexpr std::size_t k_max_sources = 32U;

class openal_audio_backend final : public audio_backend {
public:
    openal_audio_backend() {
        device_ = alcOpenDevice(nullptr);
        if (device_ == nullptr) {
            return;
        }
        context_ = alcCreateContext(device_, nullptr);
        if (context_ == nullptr) {
            alcCloseDevice(device_);
            device_ = nullptr;
            return;
        }
        if (alcMakeContextCurrent(context_) == ALC_FALSE) {
            alcDestroyContext(context_);
            alcCloseDevice(device_);
            context_ = nullptr;
            device_ = nullptr;
            return;
        }
        alListenerf(AL_GAIN, 1.0F);
        sources_.resize(k_max_sources, 0U);
        buffers_.resize(k_max_sources, 0U);
        alGenSources(static_cast<ALsizei>(k_max_sources), sources_.data());
        alGenBuffers(static_cast<ALsizei>(k_max_sources), buffers_.data());
        open_ = (alGetError() == AL_NO_ERROR);
        if (!open_) {
            cleanup();
        }
    }

    ~openal_audio_backend() override { cleanup(); }

    openal_audio_backend(const openal_audio_backend&) = delete;
    openal_audio_backend& operator=(const openal_audio_backend&) = delete;

    [[nodiscard]] bool is_open() const noexcept override { return open_; }

    void set_master_volume(float volume) noexcept override {
        if (!open_) {
            return;
        }
        alListenerf(AL_GAIN, std::clamp(volume, 0.0F, 1.0F));
    }

    void set_listener(float x, float y, float z, float yaw_deg, float pitch_deg) noexcept override {
        if (!open_) {
            return;
        }
        alListener3f(AL_POSITION, x, y, z);
        const float yaw_r = yaw_deg * k_deg_to_rad;
        const float pitch_r = pitch_deg * k_deg_to_rad;
        const float cp = std::cos(pitch_r);
        const ALfloat orientation[6] = {
            -std::sin(yaw_r) * cp, -std::sin(pitch_r), std::cos(yaw_r) * cp,
            0.0F, 1.0F, 0.0F
        };
        alListenerfv(AL_ORIENTATION, orientation);
    }

    bool play_pcm(const pcm_buffer& pcm, float volume, float pitch,
                  bool positional, float x, float y, float z) override {
        if (!open_ || pcm.empty() || (pcm.channels != 1U && pcm.channels != 2U)) {
            return false;
        }
        const std::size_t slot = next_slot_ % k_max_sources;
        next_slot_ = (slot + 1U) % k_max_sources;
        const ALuint src = sources_[slot];
        const ALuint buf = buffers_[slot];

        alSourceStop(src);
        alSourcei(src, AL_BUFFER, 0);

        const ALenum format = (pcm.channels == 1U) ? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16;
        const ALsizei byte_size = static_cast<ALsizei>(pcm.samples.size() * sizeof(std::int16_t));
        alBufferData(buf, format, pcm.samples.data(), byte_size, static_cast<ALsizei>(pcm.sample_rate));

        alSourcei(src, AL_BUFFER, static_cast<ALint>(buf));
        alSourcef(src, AL_GAIN, std::clamp(volume, 0.0F, 1.0F));
        alSourcef(src, AL_PITCH, std::clamp(pitch, 0.5F, 2.0F));
        alSourcei(src, AL_SOURCE_RELATIVE, positional ? AL_FALSE : AL_TRUE);
        if (positional) {
            alSource3f(src, AL_POSITION, x, y, z);
        } else {
            alSource3f(src, AL_POSITION, 0.0F, 0.0F, 0.0F);
        }
        alSourcePlay(src);
        return alGetError() == AL_NO_ERROR;
    }

    void stop_all() noexcept override {
        if (!open_) {
            return;
        }
        for (const ALuint src : sources_) {
            alSourceStop(src);
        }
    }

private:
    void cleanup() noexcept {
        if (context_ != nullptr) {
            alcMakeContextCurrent(context_);
            if (!sources_.empty()) {
                for (const ALuint src : sources_) {
                    if (src != 0U) {
                        alSourceStop(src);
                    }
                }
                alDeleteSources(static_cast<ALsizei>(sources_.size()), sources_.data());
                sources_.clear();
            }
            if (!buffers_.empty()) {
                alDeleteBuffers(static_cast<ALsizei>(buffers_.size()), buffers_.data());
                buffers_.clear();
            }
            alcMakeContextCurrent(nullptr);
            alcDestroyContext(context_);
            context_ = nullptr;
        }
        if (device_ != nullptr) {
            alcCloseDevice(device_);
            device_ = nullptr;
        }
        open_ = false;
    }

    ALCdevice* device_{nullptr};
    ALCcontext* context_{nullptr};
    std::vector<ALuint> sources_;
    std::vector<ALuint> buffers_;
    std::size_t next_slot_{0U};
    bool open_{false};
};

}  // namespace
#endif

std::shared_ptr<audio_backend> create_default_audio_backend() {
#ifdef MC125_HAVE_OPENAL
    auto backend = std::make_shared<openal_audio_backend>();
    if (backend->is_open()) {
        return backend;
    }
#endif
    return std::make_shared<null_audio_backend>();
}

}  // namespace mc125::audio
