#include "mc125/world/tick_clock.h"

#include <gtest/gtest.h>

namespace {

TEST(TickClockTest, AccumulatesTwentyTicksPerSecond) {
    mc125::world::tick_clock clock;
    EXPECT_EQ(clock.total_ticks(), 0);

    // 25 ms = half a tick -> 0 whole ticks, partial ~0.5
    EXPECT_EQ(clock.advance(0.025), 0);
    EXPECT_NEAR(clock.partial_tick(), 0.5F, 1e-4F);

    // Another 25 ms = 1 whole tick
    EXPECT_EQ(clock.advance(0.025), 1);
    EXPECT_EQ(clock.total_ticks(), 1);
    EXPECT_NEAR(clock.partial_tick(), 0.0F, 1e-4F);

    // 1.0 sec is clamped to max_frame_dt_sec (0.25 s = 5 ticks)
    EXPECT_EQ(clock.advance(1.0), 5);
    EXPECT_EQ(clock.total_ticks(), 6);

    clock.reset();
    EXPECT_EQ(clock.total_ticks(), 0);
    EXPECT_FLOAT_EQ(clock.partial_tick(), 0.0F);
}

}  // namespace
