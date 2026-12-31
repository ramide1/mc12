#include "mc125/world/block_ticks.h"
#include "mc125/world/local_world.h"

#include <gtest/gtest.h>

using namespace mc125::world;

TEST(BlockTicks, WaterFlowsDownAndHorizontallyAndDecays) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();

    // Place a water source at (8, 5, 8) floating above air at y=4.
    w.set_block(8, 5, 8, block_water_still, 0);
    block_tick_scheduler sched;
    sched.schedule(8, 5, 8, block_water_still, water_tick_delay);

    for (int i = 0; i < 4; ++i) {
        (void)sched.tick(w);
    }
    EXPECT_EQ(w.get_block_id(8, 4, 8), block_air);

    // Tick 5: water falls into (8, 4, 8) with falling meta=8.
    (void)sched.tick(w);
    EXPECT_EQ(w.get_block_id(8, 4, 8), block_water_flowing);
    EXPECT_EQ(w.get_metadata(8, 4, 8), 8U);

    // Tick 10: falling water spreads horizontally on solid grass (y=3) with meta=1.
    for (int i = 0; i < 5; ++i) {
        (void)sched.tick(w);
    }
    EXPECT_EQ(w.get_block_id(9, 4, 8), block_water_flowing);
    EXPECT_EQ(w.get_metadata(9, 4, 8), 1U);

    // Remove source and verify falling water decays cleanly.
    w.set_block(8, 5, 8, block_air, 0);
    sched.schedule(8, 4, 8, block_water_flowing, 1);
    (void)sched.tick(w);
    EXPECT_EQ(w.get_block_id(8, 4, 8), block_air);
}

TEST(BlockTicks, WaterAndLavaFormObsidianAndCobblestone) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();

    // Water source next to lava source -> obsidian.
    w.set_block(4, 4, 4, block_water_still, 0);
    w.set_block(5, 4, 4, block_lava_still, 0);
    EXPECT_TRUE(step_fluid_tick(w, 4, 4, 4));
    EXPECT_EQ(w.get_block_id(5, 4, 4), block_obsidian);

    // Lava flowing onto water -> cobblestone.
    w.set_block(10, 4, 4, block_lava_still, 0);
    w.set_block(11, 4, 4, block_water_still, 0);
    EXPECT_TRUE(step_fluid_tick(w, 10, 4, 4));
    EXPECT_EQ(w.get_block_id(11, 4, 4), block_cobblestone);
}

TEST(BlockTicks, RedstoneWirePropagatesAndTorchInverts) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();

    // Lit redstone torch at (2, 4, 2) powering a line of 4 wire blocks along +X.
    w.set_block(2, 4, 2, block_redstone_torch_on, 5);
    for (std::int32_t x = 3; x <= 6; ++x) {
        w.set_block(x, 4, 2, block_redstone_wire, 0);
    }
    const auto changed = propagate_redstone_network(w, 3, 4, 2);
    EXPECT_EQ(changed, 4U);
    EXPECT_EQ(w.get_metadata(3, 4, 2), 15U);
    EXPECT_EQ(w.get_metadata(4, 4, 2), 14U);
    EXPECT_EQ(w.get_metadata(5, 4, 2), 13U);
    EXPECT_EQ(w.get_metadata(6, 4, 2), 12U);

    // Torch sitting on block (8, 4, 8) inverted by powered lever adjacent to support block.
    w.set_block(8, 4, 8, 1, 0);  // stone support
    w.set_block(8, 5, 8, block_redstone_torch_on, 5);
    w.set_block(9, 4, 8, block_lever, 0x08);  // powered lever

    block_tick_scheduler sched;
    sched.schedule(8, 5, 8, block_redstone_torch_on, redstone_torch_tick_delay);
    (void)sched.tick(w);
    EXPECT_EQ(w.get_block_id(8, 5, 8), block_redstone_torch_on);
    (void)sched.tick(w);
    EXPECT_EQ(w.get_block_id(8, 5, 8), block_redstone_torch_off);
}

TEST(BlockTicks, RedstoneRepeaterRefreshesSignalTo15) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();

    // Weak wire (power 2) behind east-facing repeater (facing=1 -> input at x-1).
    w.set_block(3, 4, 4, block_redstone_wire, 2);
    w.set_block(4, 4, 4, block_redstone_repeater_off, 1);
    w.set_block(5, 4, 4, block_redstone_wire, 0);

    EXPECT_TRUE(step_redstone_repeater(w, 4, 4, 4));
    EXPECT_EQ(w.get_block_id(4, 4, 4), block_redstone_repeater_on);
    (void)propagate_redstone_network(w, 5, 4, 4);
    EXPECT_EQ(w.get_metadata(5, 4, 4), 15U);
}

TEST(BlockTicks, ButtonAndPressurePlatePowerAndReset) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();
    block_tick_scheduler sched;

    w.set_block(4, 4, 4, block_stone_button, 1);
    w.set_block(5, 4, 4, block_redstone_wire, 0);
    EXPECT_TRUE(activate_button(w, 4, 4, 4, &sched));
    EXPECT_NE(w.get_metadata(4, 4, 4) & 0x08U, 0U);
    EXPECT_EQ(w.get_metadata(5, 4, 4), 15U);

    for (int i = 0; i < 20; ++i) {
        (void)sched.tick(w);
    }
    EXPECT_EQ(w.get_metadata(4, 4, 4) & 0x08U, 0U);
    EXPECT_EQ(w.get_metadata(5, 4, 4), 0U);

    w.set_block(8, 4, 4, block_stone_pressure_plate, 0);
    w.set_block(9, 4, 4, block_redstone_wire, 0);
    EXPECT_TRUE(step_pressure_plate_tick(w, 8, 4, 4, true, &sched));
    EXPECT_EQ(w.get_metadata(9, 4, 4), 15U);
    EXPECT_TRUE(step_pressure_plate_tick(w, 8, 4, 4, false, &sched));
    EXPECT_EQ(w.get_metadata(9, 4, 4), 0U);
}

TEST(BlockTicks, BedSkipsNightWhenSafe) {
    std::int64_t world_time = 18000;
    EXPECT_FALSE(try_sleep_in_bed(world_time, true));
    EXPECT_EQ(world_time, 18000);
    EXPECT_TRUE(try_sleep_in_bed(world_time, false));
    EXPECT_EQ(world_time, 24000);

    std::int64_t noon = 6000;
    EXPECT_FALSE(try_sleep_in_bed(noon, false));
    EXPECT_EQ(noon, 6000);
}

TEST(BlockTicks, PistonExtendsAndStickyRetracts) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();

    // Sticky piston facing +X (5) at (4,4,4), lever powered at (3,4,4), stone at (5,4,4).
    w.set_block(3, 4, 4, block_lever, 0x08U);
    w.set_block(4, 4, 4, block_sticky_piston, 5U);
    w.set_block(5, 4, 4, 1U, 0U);

    EXPECT_TRUE(step_piston(w, 4, 4, 4));
    EXPECT_EQ(w.get_block_id(5, 4, 4), block_piston_head);
    EXPECT_EQ(w.get_block_id(6, 4, 4), 1U);

    // Unpower lever -> sticky piston pulls stone back to (5,4,4).
    w.set_block(3, 4, 4, block_lever, 0U);
    EXPECT_TRUE(step_piston(w, 4, 4, 4));
    EXPECT_EQ(w.get_block_id(5, 4, 4), 1U);
    EXPECT_EQ(w.get_block_id(6, 4, 4), block_air);
}

TEST(BlockTicks, SchedulerDispatchesPistonUpdate) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();
    block_tick_scheduler sched;

    w.set_block(3, 4, 4, block_lever, 0x08U);
    w.set_block(4, 4, 4, block_piston, 5U);
    w.set_block(5, 4, 4, 1U, 0U);
    sched.schedule(4, 4, 4, block_piston, 2);
    (void)sched.tick(w);
    EXPECT_EQ(w.get_block_id(5, 4, 4), 1U);
    (void)sched.tick(w);
    EXPECT_EQ(w.get_block_id(5, 4, 4), block_piston_head);
    EXPECT_EQ(w.get_block_id(6, 4, 4), 1U);
}

TEST(BlockTicks, TntDetonatesNoteBlockCyclesAndDispenserShoots) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();

    w.set_block(5, 4, 5, block_tnt, 0U);
    w.set_block(5, 3, 5, block_obsidian, 0U);
    const std::size_t cleared = detonate_tnt(w, 5, 4, 5, 2);
    EXPECT_GT(cleared, 0U);
    EXPECT_EQ(w.get_block_id(5, 4, 5), block_air);
    EXPECT_EQ(w.get_block_id(5, 3, 5), block_obsidian);

    w.set_block(2, 6, 2, block_note_block, 0U);
    EXPECT_EQ(cycle_note_block(w, 2, 6, 2), 1U);
    EXPECT_NEAR(note_block_pitch_hz(0U), 185.0F, 0.5F);
    EXPECT_NEAR(note_block_pitch_hz(12U), 370.0F, 0.5F);

    w.set_block(3, 6, 3, block_dispenser, 5U);
    projectile_manager projs;
    EXPECT_TRUE(trigger_dispenser(w, 3, 6, 3, 5U, 262, &projs));
    EXPECT_EQ(projs.size(), 1U);
    EXPECT_GT(projs.all()[0].vx, 0.0);
}
