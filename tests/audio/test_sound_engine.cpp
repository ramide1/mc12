#include "mc125/audio/sound_engine.h"

#include <gtest/gtest.h>

using namespace mc125::audio;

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
