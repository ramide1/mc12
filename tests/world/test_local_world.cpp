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

TEST(LocalWorldTest, PersistsExtendedTileEntitiesAndDoubleChest) {
    using namespace mc125::world;
    const std::string dir = "/tmp/mc125_v2_te_test";
    std::filesystem::remove_all(dir);
    {
        local_world lw;
        lw.generate_flat_chunk(0, 0);
        lw.world().set_block(2, 4, 2, 54U, 0U);
        lw.world().set_block(3, 4, 2, 54U, 0U);
        EXPECT_TRUE(lw.find_double_chest_partner(2, 4, 2).has_value());
        EXPECT_TRUE(is_music_disc_item(2256));
        EXPECT_FALSE(is_music_disc_item(1));

        lw.signs()[{4, 5, 4}] = sign_state{{"Hello", "MC 1.2.5", "Sign", "Test"}};
        lw.spawners()[{5, 5, 5}] = mob_spawner_state{"Skeleton", 40};
        lw.note_blocks()[{6, 5, 6}] = note_block_state{12};
        lw.pistons()[{7, 5, 7}] = piston_state{1, 0, 2, true, 0.5F};
        dispenser_state ds;
        ds.slots[0] = item_stack{262, 16, 0};
        lw.dispensers()[{8, 5, 8}] = ds;
        brewing_stand_state bs;
        bs.ingredient_id = 372;
        bs.bottle_damage = {0, 16, -1};
        bs.brew_time = 200;
        lw.brewing_stands()[{9, 5, 9}] = bs;
        ASSERT_TRUE(lw.save_chunk_anvil(dir, 0, 0));
    }
    {
        local_world lw2;
        ASSERT_TRUE(lw2.load_chunk_anvil(dir, 0, 0));
        ASSERT_EQ(lw2.signs().count({4, 5, 4}), 1U);
        EXPECT_EQ(lw2.signs().at({4, 5, 4}).lines[1], "MC 1.2.5");
        ASSERT_EQ(lw2.spawners().count({5, 5, 5}), 1U);
        EXPECT_EQ(lw2.spawners().at({5, 5, 5}).entity_id, "Skeleton");
        ASSERT_EQ(lw2.note_blocks().count({6, 5, 6}), 1U);
        EXPECT_EQ(lw2.note_blocks().at({6, 5, 6}).note, 12U);
        ASSERT_EQ(lw2.pistons().count({7, 5, 7}), 1U);
        EXPECT_TRUE(lw2.pistons().at({7, 5, 7}).extending);
        ASSERT_EQ(lw2.dispensers().count({8, 5, 8}), 1U);
        EXPECT_EQ(lw2.dispensers().at({8, 5, 8}).slots[0].item_id, 262);
        ASSERT_EQ(lw2.brewing_stands().count({9, 5, 9}), 1U);
        EXPECT_EQ(lw2.brewing_stands().at({9, 5, 9}).ingredient_id, 372);
    }
    std::filesystem::remove_all(dir);
}

TEST(LocalWorldTest, PersistsRecordPlayerEnchantTableAndAirportal) {
    const std::string dir = "/tmp/mc125_test_all_11_te";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    {
        mc125::world::local_world w;
        w.generate_flat_chunk(0, 0);
        w.record_players()[std::make_tuple(1, 64, 1)] = mc125::world::record_player_state{2256};
        w.enchant_tables()[std::make_tuple(2, 64, 1)] = mc125::world::enchant_table_state{};
        w.end_portals()[std::make_tuple(3, 64, 1)] = mc125::world::end_portal_state{};
        ASSERT_TRUE(w.save_chunk_anvil(dir, 0, 0));
    }
    {
        mc125::world::local_world r;
        ASSERT_TRUE(r.load_chunk_anvil(dir, 0, 0));
        ASSERT_EQ(r.record_players().count(std::make_tuple(1, 64, 1)), 1U);
        EXPECT_EQ(r.record_players().at(std::make_tuple(1, 64, 1)).record_item_id, 2256);
        EXPECT_EQ(r.enchant_tables().count(std::make_tuple(2, 64, 1)), 1U);
        EXPECT_EQ(r.end_portals().count(std::make_tuple(3, 64, 1)), 1U);
    }
    std::filesystem::remove_all(dir);
}
