#include "mc125/world/local_world.h"

#include <gtest/gtest.h>

#include <filesystem>

namespace {

TEST(LocalWorldTest, GeneratesFlatChunkAndPersistsLevelDatAndAnvil) {
    const auto tmp_dir = std::filesystem::temp_directory_path() / "mc125_test_singleplayer_world";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);

    {
        mc125::world::local_world lw;
        lw.set_name("Test SP World");
        lw.set_seed(123456789LL);
        lw.set_spawn(8, 5, -4);
        lw.set_player_pos(12.5, 6.0, -3.25);
        (void)lw.player_hotbar().add_item(89, 12);
        lw.generate_flat_chunk(0, 0);
        lw.world().apply_block_change(mc125::protocol::pkt_block_change{8, 4, 8, 89, 0});  // glowstone
        lw.world().relight_block(8, 4, 8);

        EXPECT_EQ(lw.world().get_block_id(0, 0, 0), 7U);  // bedrock
        EXPECT_EQ(lw.world().get_block_id(0, 3, 0), 2U);  // grass
        EXPECT_EQ(lw.world().get_sky_light(0, 4, 0), 15U);
        EXPECT_EQ(lw.world().get_block_light(8, 4, 8), 15U);

        ASSERT_TRUE(lw.save_level_dat(tmp_dir.string()));
        ASSERT_TRUE(lw.save_chunk_anvil(tmp_dir.string(), 0, 0));
    }

    {
        mc125::world::local_world loaded;
        ASSERT_TRUE(loaded.load_level_dat(tmp_dir.string()));
        EXPECT_EQ(loaded.name(), "Test SP World");
        EXPECT_EQ(loaded.seed(), 123456789LL);
        EXPECT_EQ(loaded.spawn_x(), 8);
        EXPECT_EQ(loaded.spawn_y(), 5);
        EXPECT_EQ(loaded.spawn_z(), -4);
        ASSERT_TRUE(loaded.has_player_pos());
        EXPECT_DOUBLE_EQ(loaded.player_x(), 12.5);
        EXPECT_DOUBLE_EQ(loaded.player_y(), 6.0);
        EXPECT_DOUBLE_EQ(loaded.player_z(), -3.25);
        EXPECT_EQ(loaded.player_hotbar().at(0).item_id, 89);
        EXPECT_EQ(loaded.player_hotbar().at(0).count, 12U);

        ASSERT_TRUE(loaded.load_chunk_anvil(tmp_dir.string(), 0, 0));
        EXPECT_EQ(loaded.world().get_block_id(0, 0, 0), 7U);
        EXPECT_EQ(loaded.world().get_block_id(0, 3, 0), 2U);
        EXPECT_EQ(loaded.world().get_block_id(8, 4, 8), 89U);
        EXPECT_EQ(loaded.world().get_sky_light(0, 4, 0), 15U);
        EXPECT_EQ(loaded.world().get_block_light(8, 4, 8), 15U);
    }

    std::filesystem::remove_all(tmp_dir, ec);
}


TEST(LocalWorldTest, GeneratesDeterministicProceduralTerrainChunk) {
    mc125::world::local_world a;
    mc125::world::local_world b;
    a.set_seed(424242LL);
    b.set_seed(424242LL);
    a.generate_terrain_chunk(0, 0);
    b.generate_terrain_chunk(0, 0);

    bool found_surface = false;
    for (int y = 0; y < 120; ++y) {
        const auto ba = a.world().get_block_id(5, y, 7);
        const auto bb = b.world().get_block_id(5, y, 7);
        EXPECT_EQ(ba, bb);
        if (ba == 2U || ba == 12U) found_surface = true;
    }
    EXPECT_EQ(a.world().get_block_id(5, 0, 7), 7U);  // bedrock
    EXPECT_TRUE(found_surface);
}


TEST(LocalWorldTest, PersistsFurnaceTileEntityInAnvil) {
    const auto tmp_dir = std::filesystem::temp_directory_path() / "mc125_test_furnace_te";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);

    {
        mc125::world::local_world lw;
        lw.generate_flat_chunk(0, 0);
        lw.world().set_block(4, 4, 4, 62U, 0U);
        mc125::world::furnace_state fs;
        fs.input = {15, 3, 0};   // iron ore
        fs.fuel = {263, 2, 0};   // coal
        fs.output = {265, 1, 0}; // iron ingot
        fs.burn_time_remaining = 800;
        fs.cook_time = 75;
        lw.furnaces()[std::make_tuple(4, 4, 4)] = fs;
        ASSERT_TRUE(lw.save_chunk_anvil(tmp_dir.string(), 0, 0));
    }

    {
        mc125::world::local_world loaded;
        ASSERT_TRUE(loaded.load_chunk_anvil(tmp_dir.string(), 0, 0));
        const auto it = loaded.furnaces().find(std::make_tuple(4, 4, 4));
        ASSERT_NE(it, loaded.furnaces().end());
        EXPECT_EQ(it->second.burn_time_remaining, 800);
        EXPECT_EQ(it->second.cook_time, 75);
        EXPECT_EQ(it->second.input.item_id, 15);
        EXPECT_EQ(it->second.input.count, 3U);
        EXPECT_EQ(it->second.fuel.item_id, 263);
        EXPECT_EQ(it->second.fuel.count, 2U);
        EXPECT_EQ(it->second.output.item_id, 265);
        EXPECT_EQ(it->second.output.count, 1U);
    }

    std::filesystem::remove_all(tmp_dir, ec);
}


TEST(LocalWorldTest, PersistsChestTileEntityInAnvil) {
    const auto tmp_dir = std::filesystem::temp_directory_path() / "mc125_test_chest_te";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);

    {
        mc125::world::local_world lw;
        lw.generate_flat_chunk(0, 0);
        lw.world().set_block(6, 4, 6, 54U, 0U);
        mc125::world::chest_state cs;
        cs.slots[0] = {264, 5, 0};   // diamond
        cs.slots[26] = {50, 32, 0};  // torch
        lw.chests()[std::make_tuple(6, 4, 6)] = cs;
        ASSERT_TRUE(lw.save_chunk_anvil(tmp_dir.string(), 0, 0));
    }

    {
        mc125::world::local_world loaded;
        ASSERT_TRUE(loaded.load_chunk_anvil(tmp_dir.string(), 0, 0));
        const auto it = loaded.chests().find(std::make_tuple(6, 4, 6));
        ASSERT_NE(it, loaded.chests().end());
        EXPECT_EQ(it->second.slots[0].item_id, 264);
        EXPECT_EQ(it->second.slots[0].count, 5U);
        EXPECT_EQ(it->second.slots[26].item_id, 50);
        EXPECT_EQ(it->second.slots[26].count, 32U);
    }

    std::filesystem::remove_all(tmp_dir, ec);
}


TEST(LocalWorldTest, GeneratesNetherAndEndChunks) {
    mc125::world::local_world nether;
    nether.set_seed(777LL);
    nether.generate_nether_chunk(0, 0);
    EXPECT_EQ(nether.world().get_block_id(4, 0, 4), 7U);    // floor bedrock
    EXPECT_EQ(nether.world().get_block_id(4, 127, 4), 7U);  // ceiling bedrock
    EXPECT_EQ(nether.world().get_block_id(4, 10, 4), 87U);  // netherrack

    mc125::world::local_world end_w;
    end_w.generate_end_chunk(0, 0);
    EXPECT_EQ(end_w.world().get_block_id(0, 60, 0), 121U);  // end stone
}

}  // namespace
