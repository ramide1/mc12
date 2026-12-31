#include "mc125/world/entity_tracker.h"

#include <gtest/gtest.h>

namespace {

TEST(EntityTrackerTest, TracksSpawnMoveTeleportVelocityAndDestroy) {
    mc125::world::entity_tracker tracker;
    mc125::world::tracked_entity e;
    e.entity_id = 10;
    e.kind = mc125::world::entity_kind::player;
    e.name = "Alex";
    e.raw_x = 64;
    e.raw_y = 2048;
    e.raw_z = -32;
    tracker.upsert(e);

    ASSERT_EQ(tracker.size(), 1U);
    ASSERT_NE(tracker.find(10), nullptr);
    EXPECT_DOUBLE_EQ(tracker.find(10)->x(), 2.0);
    EXPECT_DOUBLE_EQ(tracker.find(10)->y(), 64.0);
    EXPECT_DOUBLE_EQ(tracker.find(10)->z(), -1.0);

    tracker.apply_relative_move(10, 16, 0, -16);
    EXPECT_DOUBLE_EQ(tracker.find(10)->x(), 2.5);
    EXPECT_DOUBLE_EQ(tracker.find(10)->z(), -1.5);

    tracker.apply_look(10, 32, -8);
    EXPECT_EQ(tracker.find(10)->yaw, 32);
    EXPECT_EQ(tracker.find(10)->pitch, -8);

    tracker.apply_velocity(10, 100, -50, 25);
    EXPECT_EQ(tracker.find(10)->vx, 100);
    EXPECT_EQ(tracker.find(10)->vy, -50);
    EXPECT_EQ(tracker.find(10)->vz, 25);

    tracker.apply_teleport(10, 320, 2240, 0, 0, 0);
    EXPECT_DOUBLE_EQ(tracker.find(10)->x(), 10.0);
    EXPECT_DOUBLE_EQ(tracker.find(10)->y(), 70.0);

    tracker.remove(10);
    EXPECT_EQ(tracker.size(), 0U);
    EXPECT_EQ(tracker.find(10), nullptr);
}

}  // namespace
