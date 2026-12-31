#include "mc125/world/furnace.h"

#include <gtest/gtest.h>

namespace {

TEST(FurnaceTest, SmeltsIronOreWithCoalIn200Ticks) {
    mc125::world::furnace_state f;
    f.input = mc125::world::item_stack{15, 2, 0};   // 2 iron ore
    f.fuel = mc125::world::item_stack{263, 1, 0};   // 1 coal (1600 ticks)

    for (int i = 0; i < 200; ++i) {
        f.tick();
    }
    EXPECT_TRUE(f.is_burning());
    EXPECT_EQ(f.burn_time_remaining, 1400);
    EXPECT_TRUE(f.fuel.empty());
    EXPECT_EQ(f.input.count, 1U);
    EXPECT_EQ(f.output.item_id, 265);  // iron ingot
    EXPECT_EQ(f.output.count, 1U);

    for (int i = 0; i < 200; ++i) {
        f.tick();
    }
    EXPECT_TRUE(f.input.empty());
    EXPECT_EQ(f.output.count, 2U);
    EXPECT_EQ(f.cook_time, 0);
}

TEST(FurnaceTest, RejectsInvalidFuel) {
    EXPECT_EQ(mc125::world::furnace_fuel_burn_ticks(4), 0);   // cobblestone
    EXPECT_EQ(mc125::world::furnace_fuel_burn_ticks(263), 1600);
    EXPECT_EQ(mc125::world::furnace_fuel_burn_ticks(327), 20000);
}

}  // namespace
