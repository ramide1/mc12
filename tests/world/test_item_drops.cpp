#include "mc125/world/item_drops.h"
#include "mc125/world/local_world.h"

#include <gtest/gtest.h>

using namespace mc125::world;

TEST(ItemDropsTest, DropFallsOntoFloorAndRespectsPickupDelay) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);  // grass top at y=3 (floor surface at y=4.0)

    item_drop_manager drops;
    const auto id = drops.spawn(8.5, 6.0, 8.5, 4, 1);
    EXPECT_GT(id, 0);
    EXPECT_EQ(drops.size(), 1U);

    hotbar hb;
    // Immediately after spawn, pickup delay blocks collection.
    EXPECT_EQ(drops.collect_near(8.5, 6.0, 8.5, 2.0, hb), 0U);

    for (int i = 0; i < 40; ++i) {
        drops.tick(lw.world());
    }
    ASSERT_EQ(drops.size(), 1U);
    EXPECT_NEAR(drops.all()[0].y, 4.125, 0.01);
    EXPECT_EQ(drops.all()[0].pickup_delay_ticks, 0);
}

TEST(ItemDropsTest, CollectsDropIntoHotbarAndSyncsTracker) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);

    item_drop_manager drops;
    (void)drops.spawn(4.5, 4.5, 4.5, 17, 3);  // 3 oak logs

    entity_tracker tracker;
    drops.sync_to_tracker(tracker);
    EXPECT_EQ(tracker.size(), 1U);

    for (int i = 0; i < item_drop_manager::default_pickup_delay; ++i) {
        drops.tick(lw.world());
    }

    hotbar hb;
    EXPECT_EQ(drops.collect_near(4.5, 4.5, 4.5, 1.5, hb), 1U);
    EXPECT_TRUE(drops.empty());
    EXPECT_EQ(hb.at(0).item_id, 17);
    EXPECT_EQ(hb.at(0).count, 3U);

    drops.sync_to_tracker(tracker);
    EXPECT_EQ(tracker.size(), 0U);
}

TEST(ItemDropsTest, DespawnsAfter6000Ticks) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);

    item_drop_manager drops;
    (void)drops.spawn(2.5, 5.0, 2.5, 1, 1);
    for (int i = 0; i < item_drop_manager::max_age_ticks; ++i) {
        drops.tick(lw.world());
    }
    EXPECT_TRUE(drops.empty());
}
