#include "mc125/audio/audio_decoder.h"

#include "mc125/assets/zip_reader.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <utility>

#ifdef MC125_HAVE_VORBISFILE
#include <vorbis/vorbisfile.h>
#endif

namespace mc125::audio {
namespace {

[[nodiscard]] std::uint16_t read_u16_le(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[0]) |
                                      (static_cast<std::uint16_t>(p[1]) << 8U));
}

[[nodiscard]] std::uint32_t read_u32_le(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

[[nodiscard]] bool has_tag(const std::uint8_t* p, const char* tag) noexcept {
    return std::memcmp(p, tag, 4) == 0;
}

[[nodiscard]] std::string to_lower_ascii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

#ifdef MC125_HAVE_VORBISFILE
struct mem_ogg_cursor {
    const std::uint8_t* data{nullptr};
    std::size_t size{0};
    std::size_t pos{0};
};

std::size_t ogg_mem_read(void* ptr, std::size_t size, std::size_t nmemb, void* datasource) {
    auto* cur = static_cast<mem_ogg_cursor*>(datasource);
    if (cur == nullptr || size == 0 || nmemb == 0 || cur->pos >= cur->size) {
        return 0;
    }
    const std::size_t remaining = cur->size - cur->pos;
    const std::size_t max_items = remaining / size;
    const std::size_t count = std::min(nmemb, max_items);
    const std::size_t bytes = count * size;
    if (bytes > 0) {
        std::memcpy(ptr, cur->data + cur->pos, bytes);
        cur->pos += bytes;
    }
    return count;
}

int ogg_mem_seek(void* datasource, ogg_int64_t offset, int whence) {
    auto* cur = static_cast<mem_ogg_cursor*>(datasource);
    if (cur == nullptr) {
        return -1;
    }
    ogg_int64_t target = 0;
    if (whence == SEEK_SET) {
        target = offset;
    } else if (whence == SEEK_CUR) {
        target = static_cast<ogg_int64_t>(cur->pos) + offset;
    } else if (whence == SEEK_END) {
        target = static_cast<ogg_int64_t>(cur->size) + offset;
    } else {
        return -1;
    }
    if (target < 0 || static_cast<std::size_t>(target) > cur->size) {
        return -1;
    }
    cur->pos = static_cast<std::size_t>(target);
    return 0;
}

long ogg_mem_tell(void* datasource) {
    const auto* cur = static_cast<const mem_ogg_cursor*>(datasource);
    return cur == nullptr ? -1L : static_cast<long>(cur->pos);
}
#endif

}  // namespace

bool is_wav_data(const std::vector<std::uint8_t>& bytes) noexcept {
    return bytes.size() >= 12U && has_tag(bytes.data(), "RIFF") && has_tag(bytes.data() + 8U, "WAVE");
}

bool is_ogg_data(const std::vector<std::uint8_t>& bytes) noexcept {
    return bytes.size() >= 4U && has_tag(bytes.data(), "OggS");
}

std::optional<pcm_buffer> decode_wav(const std::vector<std::uint8_t>& bytes) {
    if (!is_wav_data(bytes)) {
        return std::nullopt;
    }

    bool have_fmt = false;
    std::uint16_t audio_format = 0;
    std::uint16_t channels = 0;
    std::uint32_t sample_rate = 0;
    std::uint16_t bits_per_sample = 0;
    const std::uint8_t* data_ptr = nullptr;
    std::size_t data_size = 0;

    std::size_t offset = 12U;
    while (offset + 8U <= bytes.size()) {
        const std::uint8_t* chunk_hdr = bytes.data() + offset;
        const std::uint32_t chunk_size = read_u32_le(chunk_hdr + 4U);
        const std::size_t payload_offset = offset + 8U;
        if (payload_offset + chunk_size > bytes.size()) {
            return std::nullopt;
        }
        const std::uint8_t* payload = bytes.data() + payload_offset;

        if (has_tag(chunk_hdr, "fmt ")) {
            if (chunk_size < 16U) {
                return std::nullopt;
            }
            audio_format = read_u16_le(payload);
            channels = read_u16_le(payload + 2U);
            sample_rate = read_u32_le(payload + 4U);
            bits_per_sample = read_u16_le(payload + 14U);
            have_fmt = true;
        } else if (has_tag(chunk_hdr, "data")) {
            data_ptr = payload;
            data_size = chunk_size;
        }

        const std::size_t padded = static_cast<std::size_t>(chunk_size) + (chunk_size & 1U);
        if (payload_offset + padded < payload_offset) {
            return std::nullopt;
        }
        offset = payload_offset + padded;
    }

    if (!have_fmt || data_ptr == nullptr || channels == 0 || sample_rate == 0) {
        return std::nullopt;
    }

    pcm_buffer out;
    out.sample_rate = sample_rate;
    out.channels = channels;

    if (audio_format == 1U && bits_per_sample == 8U) {
        out.samples.reserve(data_size);
        for (std::size_t i = 0; i < data_size; ++i) {
            const int centered = static_cast<int>(data_ptr[i]) - 128;
            out.samples.push_back(static_cast<std::int16_t>(centered * 256));
        }
    } else if (audio_format == 1U && bits_per_sample == 16U) {
        const std::size_t count = data_size / 2U;
        out.samples.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            const std::uint16_t u = read_u16_le(data_ptr + (i * 2U));
            out.samples.push_back(static_cast<std::int16_t>(u));
        }
    } else if (audio_format == 1U && bits_per_sample == 24U) {
        const std::size_t count = data_size / 3U;
        out.samples.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            const std::uint8_t* p = data_ptr + (i * 3U);
            const std::uint16_t top16 = read_u16_le(p + 1U);
            out.samples.push_back(static_cast<std::int16_t>(top16));
        }
    } else if (audio_format == 3U && bits_per_sample == 32U) {
        const std::size_t count = data_size / 4U;
        out.samples.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            float sample = 0.0F;
            std::memcpy(&sample, data_ptr + (i * 4U), sizeof(float));
            if (!std::isfinite(sample)) {
                sample = 0.0F;
            }
            const float clamped = std::clamp(sample, -1.0F, 1.0F);
            out.samples.push_back(static_cast<std::int16_t>(std::lrintf(clamped * 32767.0F)));
        }
    } else {
        return std::nullopt;
    }

    if (out.empty()) {
        return std::nullopt;
    }
    return out;
}

std::optional<pcm_buffer> decode_ogg(const std::vector<std::uint8_t>& bytes) {
    if (!is_ogg_data(bytes)) {
        return std::nullopt;
    }
#ifdef MC125_HAVE_VORBISFILE
    mem_ogg_cursor cursor{bytes.data(), bytes.size(), 0U};
    ov_callbacks cbs{ogg_mem_read, ogg_mem_seek, nullptr, ogg_mem_tell};
    OggVorbis_File vf;
    if (ov_open_callbacks(&cursor, &vf, nullptr, 0, cbs) != 0) {
        return std::nullopt;
    }
    vorbis_info* info = ov_info(&vf, -1);
    if (info == nullptr || info->channels <= 0 || info->rate <= 0) {
        ov_clear(&vf);
        return std::nullopt;
    }
    pcm_buffer out;
    out.channels = static_cast<std::uint16_t>(info->channels);
    out.sample_rate = static_cast<std::uint32_t>(info->rate);

    char chunk[4096];
    int bitstream = 0;
    for (;;) {
        const long ret = ov_read(&vf, chunk, static_cast<int>(sizeof(chunk)), 0, 2, 1, &bitstream);
        if (ret == 0) {
            break;
        }
        if (ret < 0) {
            ov_clear(&vf);
            return std::nullopt;
        }
        const std::size_t sample_count = static_cast<std::size_t>(ret) / 2U;
        const std::size_t old_size = out.samples.size();
        out.samples.resize(old_size + sample_count);
        std::memcpy(out.samples.data() + old_size, chunk, sample_count * 2U);
    }
    ov_clear(&vf);
    if (out.empty()) {
        return std::nullopt;
    }
    return out;
#else
    return std::nullopt;
#endif
}

std::optional<pcm_buffer> decode_audio(const std::vector<std::uint8_t>& bytes) {
    if (is_wav_data(bytes)) {
        return decode_wav(bytes);
    }
    if (is_ogg_data(bytes)) {
        return decode_ogg(bytes);
    }
    return std::nullopt;
}

std::string sound_key_from_path(const std::string& path) {
    std::string norm = path;
    for (char& c : norm) {
        if (c == '\\') {
            c = '/';
        }
    }
    const std::string lower = to_lower_ascii(norm);

    std::size_t start = std::string::npos;
    for (const char* prefix : {"resources/sound/", "resources/newsound/", "sound/", "newsound/"}) {
        const std::size_t plen = std::strlen(prefix);
        if (lower.compare(0U, plen, prefix) == 0) {
            start = plen;
            break;
        }
    }
    if (start == std::string::npos) {
        return {};
    }

    std::string rel = lower.substr(start);
    const std::size_t dot = rel.rfind('.');
    if (dot == std::string::npos) {
        return {};
    }
    const std::string ext = rel.substr(dot);
    if (ext != ".wav" && ext != ".ogg") {
        return {};
    }
    rel.resize(dot);

    // Strip trailing variant digits (e.g. "dig/stone1" -> "dig/stone").
    while (!rel.empty() && std::isdigit(static_cast<unsigned char>(rel.back())) != 0) {
        rel.pop_back();
    }
    if (rel.empty()) {
        return {};
    }
    for (char& c : rel) {
        if (c == '/') {
            c = '.';
        }
    }
    return rel;
}

void sound_bank::register_pcm(const std::string& asset_key, pcm_buffer pcm) {
    if (asset_key.empty() || pcm.empty()) {
        return;
    }
    sounds_[asset_key].push_back(std::move(pcm));
}

std::size_t sound_bank::load_from_zip(const assets::zip_reader& zip) {
    std::size_t loaded = 0U;
    for (const std::string& entry : zip.list_entries()) {
        const std::string key = sound_key_from_path(entry);
        if (key.empty()) {
            continue;
        }
        const auto data = zip.read_entry(entry);
        if (!data.has_value()) {
            continue;
        }
        auto pcm = decode_audio(*data);
        if (!pcm.has_value()) {
            continue;
        }
        register_pcm(key, std::move(*pcm));
        ++loaded;
    }
    return loaded;
}

const pcm_buffer* sound_bank::find(const std::string& asset_key, std::size_t variant) const noexcept {
    const auto it = sounds_.find(asset_key);
    if (it == sounds_.end() || it->second.empty()) {
        return nullptr;
    }
    return &it->second[variant % it->second.size()];
}

std::size_t sound_bank::variant_count(const std::string& asset_key) const noexcept {
    const auto it = sounds_.find(asset_key);
    return it == sounds_.end() ? 0U : it->second.size();
}

}  // namespace mc125::audio
