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

TEST(BlockTicks, V2QuasiPowerRandomTicksEndPortalAndItems) {
    using namespace mc125::world;
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();
    // Quasi-connectivity: lever above piston position
    w.set_block(4, 11, 4, block_lever, 0x08U);
    EXPECT_TRUE(is_block_quasi_powered(w, 4, 10, 4));

    // Random block ticks: wheat grows, sugarcane grows, sapling grows
    mc125::rng::java_random rng(42);
    w.set_block(2, 5, 2, 59U, 0U);
    bool wheat_grew = false;
    for (int i = 0; i < 20 && !wheat_grew; ++i) {
        wheat_grew = step_random_block_tick(w, 2, 5, 2, rng);
    }
    EXPECT_TRUE(wheat_grew);

    w.set_block(3, 5, 3, 83U, 0U);
    EXPECT_TRUE(step_random_block_tick(w, 3, 5, 3, rng));
    EXPECT_EQ(w.get_block_id(3, 6, 3), 83U);

    w.set_block(6, 5, 6, 6U, 0U);
    EXPECT_TRUE(step_random_block_tick(w, 6, 5, 6, rng));
    EXPECT_EQ(w.get_block_id(6, 5, 6), 17U);

    // End portal activation: fill 11 frames with eye (0x04), 12th triggers portal (119)
    for (int i = -1; i <= 1; ++i) {
        w.set_block(8 + i, 20, 6, 120U, 0x04U);
        w.set_block(8 + i, 20, 10, 120U, 0x04U);
        w.set_block(6, 20, 8 + i, 120U, 0x04U);
        w.set_block(10, 20, 8 + i, 120U, (i == 1) ? 0x00U : 0x04U);
    }
    EXPECT_TRUE(try_activate_end_portal(w, 10, 20, 9));
    EXPECT_EQ(w.get_block_id(8, 20, 8), 119U);

    // Bow charge, bucket scoop/place, flint & steel
    EXPECT_GT(charge_bow_velocity(20), charge_bow_velocity(5));
    EXPECT_GT(charge_bow_damage(20), charge_bow_damage(5));

    w.set_block(1, 5, 1, 9U, 0U);
    EXPECT_EQ(try_use_bucket(w, 1, 5, 1, 325), 326);
    EXPECT_EQ(w.get_block_id(1, 5, 1), 0U);
    EXPECT_EQ(try_use_bucket(w, 1, 5, 1, 326), 325);
    EXPECT_EQ(w.get_block_id(1, 5, 1), 9U);

    w.set_block(2, 12, 2, 0U, 0U);
    EXPECT_TRUE(try_use_flint_and_steel(w, 2, 12, 2));
    EXPECT_EQ(w.get_block_id(2, 12, 2), 51U);

    // Fishing bobber in water triggers bite
    fishing_bobber bob;
    bob.x = 1.5; bob.y = 5.5; bob.z = 1.5; bob.ticks_until_bite = 2;
    bob.tick(w, rng);
    EXPECT_TRUE(bob.in_water);
    EXPECT_FALSE(bob.bite_ready);
    bob.tick(w, rng);
    EXPECT_TRUE(bob.bite_ready);
}

TEST(BlockTicks, RedstoneLampTogglesWithPower) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();
    w.set_block(4, 10, 4, block_redstone_lamp_off, 0U);
    EXPECT_FALSE(step_redstone_lamp(w, 4, 10, 4));
    EXPECT_EQ(w.get_block_id(4, 10, 4), block_redstone_lamp_off);

    // Adjacent lit redstone torch powers lamp 123 -> 124
    w.set_block(5, 10, 4, block_redstone_torch_on, 0U);
    block_tick_scheduler sched;
    sched.schedule(4, 10, 4, block_redstone_lamp_off, 0);
    EXPECT_EQ(sched.tick(w), 1U);
    EXPECT_EQ(w.get_block_id(4, 10, 4), block_redstone_lamp_on);

    // Removing power turns lamp back 124 -> 123
    w.set_block(5, 10, 4, block_air, 0U);
    EXPECT_TRUE(step_redstone_lamp(w, 4, 10, 4));
    EXPECT_EQ(w.get_block_id(4, 10, 4), block_redstone_lamp_off);
}

TEST(BlockTicks, FallingSandAndGravelDropThroughAirAndWater) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();

    // Sand at y=10 over air + water at y=5 drops onto solid flat ground at y=4
    w.set_block(7, 10, 7, 12U, 0U);
    w.set_block(7, 5, 7, block_water_still, 0U);
    w.set_block(7, 3, 7, 1U, 0U);
    for (int y = 4; y < 10; ++y) {
        if (y != 5) w.set_block(7, y, 7, block_air, 0U);
    }
    block_tick_scheduler sched;
    sched.schedule(7, 10, 7, 12U, 0);
    EXPECT_EQ(sched.tick(w), 1U);
    EXPECT_EQ(w.get_block_id(7, 10, 7), block_air);
    EXPECT_EQ(w.get_block_id(7, 4, 7), 12U);

    // Gravel resting on solid stone does not move
    w.set_block(7, 5, 7, 13U, 0U);
    EXPECT_FALSE(step_falling_block(w, 7, 5, 7));
    EXPECT_EQ(w.get_block_id(7, 5, 7), 13U);
}
