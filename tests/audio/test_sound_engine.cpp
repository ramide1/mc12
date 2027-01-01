#include "mc125/assets/zip_reader.h"
#include "mc125/audio/audio_backend.h"
#include "mc125/audio/audio_decoder.h"
#include "mc125/audio/sound_engine.h"

#include <gtest/gtest.h>
#include <zlib.h>

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace mc125::audio;

namespace {

void append_u16_le(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
}

void append_u32_le(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
}

void append_tag(std::vector<std::uint8_t>& out, const char* tag) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<std::uint8_t>(tag[i]));
    }
}

std::vector<std::uint8_t> make_wav_16bit_mono(std::uint32_t sample_rate,
                                              const std::vector<std::int16_t>& samples,
                                              bool add_junk_chunk = false) {
    const std::uint32_t data_bytes = static_cast<std::uint32_t>(samples.size() * 2U);
    const std::uint32_t junk_bytes = add_junk_chunk ? 12U : 0U;  // header(8) + payload(4)
    std::vector<std::uint8_t> out;
    append_tag(out, "RIFF");
    append_u32_le(out, 4U + 24U + junk_bytes + 8U + data_bytes);
    append_tag(out, "WAVE");
    append_tag(out, "fmt ");
    append_u32_le(out, 16U);
    append_u16_le(out, 1U);  // PCM
    append_u16_le(out, 1U);  // mono
    append_u32_le(out, sample_rate);
    append_u32_le(out, sample_rate * 2U);
    append_u16_le(out, 2U);
    append_u16_le(out, 16U);
    if (add_junk_chunk) {
        append_tag(out, "JUNK");
        append_u32_le(out, 4U);
        append_u32_le(out, 0xDEADBEEFU);
    }
    append_tag(out, "data");
    append_u32_le(out, data_bytes);
    for (std::int16_t s : samples) {
        append_u16_le(out, static_cast<std::uint16_t>(s));
    }
    return out;
}

std::vector<std::uint8_t> make_stored_zip(const std::string& name,
                                          const std::vector<std::uint8_t>& payload) {
    const auto crc = static_cast<std::uint32_t>(::crc32(0UL, payload.data(), static_cast<uInt>(payload.size())));
    std::vector<std::uint8_t> z;
    // Local file header
    append_u32_le(z, 0x04034B50U);
    append_u16_le(z, 20U);
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);  // stored
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);
    append_u32_le(z, crc);
    append_u32_le(z, static_cast<std::uint32_t>(payload.size()));
    append_u32_le(z, static_cast<std::uint32_t>(payload.size()));
    append_u16_le(z, static_cast<std::uint16_t>(name.size()));
    append_u16_le(z, 0U);
    z.insert(z.end(), name.begin(), name.end());
    z.insert(z.end(), payload.begin(), payload.end());

    const auto cd_offset = static_cast<std::uint32_t>(z.size());
    // Central directory header
    append_u32_le(z, 0x02014B50U);
    append_u16_le(z, 20U);
    append_u16_le(z, 20U);
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);  // stored
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);
    append_u32_le(z, crc);
    append_u32_le(z, static_cast<std::uint32_t>(payload.size()));
    append_u32_le(z, static_cast<std::uint32_t>(payload.size()));
    append_u16_le(z, static_cast<std::uint16_t>(name.size()));
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);
    append_u32_le(z, 0U);
    append_u32_le(z, 0U);
    z.insert(z.end(), name.begin(), name.end());
    const auto cd_size = static_cast<std::uint32_t>(z.size()) - cd_offset;

    // EOCD
    append_u32_le(z, 0x06054B50U);
    append_u16_le(z, 0U);
    append_u16_le(z, 0U);
    append_u16_le(z, 1U);
    append_u16_le(z, 1U);
    append_u32_le(z, cd_size);
    append_u32_le(z, cd_offset);
    append_u16_le(z, 0U);
    return z;
}

}  // namespace

TEST(SoundEngineTest, QueuesScalesAndDrainsEvents) {
    sound_engine engine;
    engine.set_master_volume(0.5F);
    engine.play(sound_event::block_break, 0.8F, 1.2F);
    engine.play(sound_event::pickup, 1.0F, 1.0F);

    ASSERT_EQ(engine.pending_count(), 2U);
    const auto drained = engine.drain();
    EXPECT_EQ(engine.pending_count(), 0U);
    ASSERT_EQ(drained.size(), 2U);
    EXPECT_NEAR(drained[0].volume, 0.4F, 0.001F);
    EXPECT_EQ(drained[0].asset_key, "dig.stone");
    EXPECT_EQ(drained[1].asset_key, "random.pop");
}

TEST(SoundEngineTest, MuteSuppressesQueuedEvents) {
    sound_engine engine;
    engine.set_muted(true);
    engine.play(sound_event::hurt);
    EXPECT_EQ(engine.pending_count(), 0U);
}

TEST(SoundEngineTest, DecodesWavFormatsAndSkipsUnknownChunks) {
    const std::vector<std::int16_t> src{0, 1000, -1000, 32767, -32768};
    const auto wav16 = make_wav_16bit_mono(22050U, src, true);
    ASSERT_TRUE(is_wav_data(wav16));
    const auto decoded = decode_wav(wav16);
    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(decoded->sample_rate, 22050U);
    EXPECT_EQ(decoded->channels, 1U);
    EXPECT_EQ(decoded->samples, src);
    EXPECT_GT(decoded->duration_seconds(), 0.0);

    // 8-bit unsigned PCM
    std::vector<std::uint8_t> wav8;
    append_tag(wav8, "RIFF");
    append_u32_le(wav8, 36U + 2U);
    append_tag(wav8, "WAVE");
    append_tag(wav8, "fmt ");
    append_u32_le(wav8, 16U);
    append_u16_le(wav8, 1U);
    append_u16_le(wav8, 1U);
    append_u32_le(wav8, 11025U);
    append_u32_le(wav8, 11025U);
    append_u16_le(wav8, 1U);
    append_u16_le(wav8, 8U);
    append_tag(wav8, "data");
    append_u32_le(wav8, 2U);
    wav8.push_back(128U);
    wav8.push_back(255U);
    const auto d8 = decode_wav(wav8);
    ASSERT_TRUE(d8.has_value());
    ASSERT_EQ(d8->samples.size(), 2U);
    EXPECT_EQ(d8->samples[0], 0);
    EXPECT_GT(d8->samples[1], 30000);

    // IEEE 32-bit float PCM
    std::vector<std::uint8_t> wavf;
    append_tag(wavf, "RIFF");
    append_u32_le(wavf, 36U + 8U);
    append_tag(wavf, "WAVE");
    append_tag(wavf, "fmt ");
    append_u32_le(wavf, 16U);
    append_u16_le(wavf, 3U);
    append_u16_le(wavf, 1U);
    append_u32_le(wavf, 44100U);
    append_u32_le(wavf, 44100U * 4U);
    append_u16_le(wavf, 4U);
    append_u16_le(wavf, 32U);
    append_tag(wavf, "data");
    append_u32_le(wavf, 8U);
    const float fvals[2] = {0.5F, -1.0F};
    const auto* fp = reinterpret_cast<const std::uint8_t*>(fvals);
    wavf.insert(wavf.end(), fp, fp + 8U);
    const auto df = decode_wav(wavf);
    ASSERT_TRUE(df.has_value());
    ASSERT_EQ(df->samples.size(), 2U);
    EXPECT_NEAR(df->samples[0], 16384, 2);
    EXPECT_EQ(df->samples[1], -32767);
}

TEST(SoundEngineTest, RejectsInvalidWavAndDetectsOggMagic) {
    const std::vector<std::uint8_t> bad{'N', 'O', 'P', 'E'};
    EXPECT_FALSE(is_wav_data(bad));
    EXPECT_FALSE(decode_wav(bad).has_value());

    const std::vector<std::uint8_t> ogg_hdr{'O', 'g', 'g', 'S', 0, 2, 0, 0};
    EXPECT_TRUE(is_ogg_data(ogg_hdr));
    EXPECT_FALSE(decode_ogg(ogg_hdr).has_value());
}

TEST(SoundEngineTest, SoundBankLoadsZipAndFlushesToBackend) {
    EXPECT_EQ(sound_key_from_path("sound/dig/stone1.wav"), "dig.stone");
    EXPECT_EQ(sound_key_from_path("resources/newsound/random/pop.ogg"), "random.pop");
    EXPECT_TRUE(sound_key_from_path("textures/terrain.png").empty());

    const auto wav = make_wav_16bit_mono(22050U, {100, -100, 200, -200});
    const auto zip_bytes = make_stored_zip("sound/dig/stone1.wav", wav);
    const auto zip = mc125::assets::zip_reader::parse(zip_bytes);
    ASSERT_TRUE(zip.has_value());

    auto bank = std::make_shared<sound_bank>();
    EXPECT_EQ(bank->load_from_zip(*zip), 1U);
    EXPECT_EQ(bank->variant_count("dig.stone"), 1U);

    auto backend = std::make_shared<null_audio_backend>();
    sound_engine engine;
    engine.set_backend(backend);
    engine.set_sound_bank(bank);
    engine.set_listener(10.0F, 64.0F, -5.0F, 90.0F, 0.0F);
    engine.play_at(sound_event::block_break, 12.5F, 64.0F, -5.0F, 0.75F, 1.1F);
    engine.play(sound_event::ui_click);

    EXPECT_EQ(engine.flush(), 1U);
    EXPECT_EQ(backend->played_count(), 1U);
    EXPECT_TRUE(backend->last_positional());
    EXPECT_FLOAT_EQ(backend->last_x(), 12.5F);
    EXPECT_FLOAT_EQ(backend->last_y(), 64.0F);
    EXPECT_FLOAT_EQ(backend->last_z(), -5.0F);
    EXPECT_NEAR(backend->last_volume(), 0.75F, 0.001F);
    EXPECT_NEAR(backend->last_pitch(), 1.1F, 0.001F);
    EXPECT_FLOAT_EQ(backend->listener_x(), 10.0F);
}

TEST(SoundEngineTest, ResolvesMaterialBlockSoundsAndPlaysByKey) {
    EXPECT_EQ(sound_engine::block_break_key(1U), "dig.stone");
    EXPECT_EQ(sound_engine::block_break_key(2U), "dig.grass");
    EXPECT_EQ(sound_engine::block_break_key(5U), "dig.wood");
    EXPECT_EQ(sound_engine::block_break_key(12U), "dig.sand");
    EXPECT_EQ(sound_engine::block_break_key(20U), "random.glass");
    EXPECT_EQ(sound_engine::block_break_key(35U), "dig.cloth");
    EXPECT_EQ(sound_engine::block_step_key(17U), "step.wood");
    EXPECT_EQ(sound_engine::block_step_key(12U), "step.sand");

    auto bank = std::make_shared<sound_bank>();
    pcm_buffer pcm{22050U, 1U, {50, -50, 100, -100}};
    bank->register_pcm("dig.wood", pcm);

    auto backend = std::make_shared<null_audio_backend>();
    sound_engine engine;
    engine.set_backend(backend);
    engine.set_sound_bank(bank);
    engine.play_key_at(sound_engine::block_break_key(5U), 1.0F, 4.0F, 2.0F, 0.9F, 1.0F);
    EXPECT_EQ(engine.flush(), 1U);
    EXPECT_EQ(backend->played_count(), 1U);
    EXPECT_NEAR(backend->last_volume(), 0.9F, 0.001F);
}

TEST(SoundEngineTest, MapsExtendedVanillaBlockSoundMaterials) {
    EXPECT_EQ(sound_engine::block_break_key(83U), "dig.grass");
    EXPECT_EQ(sound_engine::block_break_key(106U), "dig.grass");
    EXPECT_EQ(sound_engine::block_break_key(111U), "dig.grass");
    EXPECT_EQ(sound_engine::block_break_key(110U), "dig.gravel");
    EXPECT_EQ(sound_engine::block_break_key(88U), "dig.sand");
    EXPECT_EQ(sound_engine::block_break_key(96U), "dig.wood");
    EXPECT_EQ(sound_engine::block_break_key(107U), "dig.wood");
    EXPECT_EQ(sound_engine::block_break_key(25U), "dig.wood");
    EXPECT_EQ(sound_engine::block_break_key(84U), "dig.wood");
    EXPECT_EQ(sound_engine::block_break_key(80U), "dig.cloth");
    EXPECT_EQ(sound_engine::block_break_key(123U), "random.glass");
    EXPECT_EQ(sound_engine::block_step_key(124U), "step.stone");
    EXPECT_EQ(sound_engine::block_step_key(107U), "step.wood");
    EXPECT_EQ(sound_engine::block_step_key(112U), "step.stone");
}
