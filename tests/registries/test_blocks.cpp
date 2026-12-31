#include "mc125/registries/blocks.h"

#include <gtest/gtest.h>

namespace {

using namespace mc125::registries;

TEST(RegistriesTest, VanillaBlockPropertiesMatchSpec) {
    const auto& stone = get_block_info(1);
    EXPECT_EQ(stone.name, "stone");
    EXPECT_TRUE(stone.solid);
    EXPECT_TRUE(stone.opaque);
    EXPECT_EQ(stone.light_opacity, 15U);

    const auto& glass = get_block_info(20);
    EXPECT_EQ(glass.name, "glass");
    EXPECT_TRUE(glass.solid);
    EXPECT_FALSE(glass.opaque);
    EXPECT_EQ(glass.light_opacity, 0U);

    const auto& glow = get_block_info(89);
    EXPECT_EQ(glow.name, "glowstone");
    EXPECT_EQ(glow.light_emission, 15U);

    const auto& egg = get_block_info(122);
    EXPECT_EQ(egg.name, "dragon_egg");
    EXPECT_TRUE(is_valid_vanilla_block_id(122));
    EXPECT_FALSE(is_valid_vanilla_block_id(125));
}

}  // namespace

TEST(RegistriesTest, RedstoneLamps123And124MatchVanilla) {
    EXPECT_TRUE(mc125::registries::is_valid_vanilla_block_id(123U));
    EXPECT_TRUE(mc125::registries::is_valid_vanilla_block_id(124U));
    EXPECT_EQ(mc125::registries::get_block_info(123U).light_emission, 0U);
    EXPECT_EQ(mc125::registries::get_block_info(124U).light_emission, 15U);
}
