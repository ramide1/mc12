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

        ASSERT_TRUE(loaded.load_chunk_anvil(tmp_dir.string(), 0, 0));
        EXPECT_EQ(loaded.world().get_block_id(0, 0, 0), 7U);
        EXPECT_EQ(loaded.world().get_block_id(0, 3, 0), 2U);
        EXPECT_EQ(loaded.world().get_block_id(8, 4, 8), 89U);
        EXPECT_EQ(loaded.world().get_sky_light(0, 4, 0), 15U);
        EXPECT_EQ(loaded.world().get_block_light(8, 4, 8), 15U);
    }

    std::filesystem::remove_all(tmp_dir, ec);
}

}  // namespace
