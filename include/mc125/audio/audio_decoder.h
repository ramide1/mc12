#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace mc125::assets {
class zip_reader;
}

namespace mc125::audio {

// Interleaved signed 16-bit PCM audio buffer.
struct pcm_buffer {
    std::uint32_t sample_rate{44100};
    std::uint16_t channels{1};
    std::vector<std::int16_t> samples;

    [[nodiscard]] bool empty() const noexcept { return samples.empty() || channels == 0 || sample_rate == 0; }
    [[nodiscard]] std::size_t frame_count() const noexcept {
        return channels == 0 ? 0 : (samples.size() / channels);
    }
    [[nodiscard]] double duration_seconds() const noexcept {
        if (empty()) {
            return 0.0;
        }
        return static_cast<double>(frame_count()) / static_cast<double>(sample_rate);
    }
};

[[nodiscard]] bool is_wav_data(const std::vector<std::uint8_t>& bytes) noexcept;
[[nodiscard]] bool is_ogg_data(const std::vector<std::uint8_t>& bytes) noexcept;

// Clean-room RIFF WAV decoder supporting PCM 8/16/24-bit and IEEE 32-bit float.
[[nodiscard]] std::optional<pcm_buffer> decode_wav(const std::vector<std::uint8_t>& bytes);

// OGG Vorbis decoder. Uses libvorbisfile when MC125_HAVE_VORBISFILE is enabled;
// returns std::nullopt cleanly on headless builds without libvorbisfile.
[[nodiscard]] std::optional<pcm_buffer> decode_ogg(const std::vector<std::uint8_t>& bytes);

[[nodiscard]] std::optional<pcm_buffer> decode_audio(const std::vector<std::uint8_t>& bytes);

// Normalizes a sound archive path (e.g. "sound/dig/stone1.wav") to a vanilla
// MC 1.2.5 sound key (e.g. "dig.stone"). Returns empty string if unrecognized.
[[nodiscard]] std::string sound_key_from_path(const std::string& path);

// Stores decoded PCM variants indexed by vanilla sound asset key.
class sound_bank {
public:
    void register_pcm(const std::string& asset_key, pcm_buffer pcm);
    std::size_t load_from_zip(const assets::zip_reader& zip);

    [[nodiscard]] const pcm_buffer* find(const std::string& asset_key, std::size_t variant = 0) const noexcept;
    [[nodiscard]] std::size_t variant_count(const std::string& asset_key) const noexcept;
    [[nodiscard]] std::size_t key_count() const noexcept { return sounds_.size(); }
    void clear() noexcept { sounds_.clear(); }

private:
    std::map<std::string, std::vector<pcm_buffer>> sounds_;
};

}  // namespace mc125::audio
