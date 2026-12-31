#include "mc125/world/local_world.h"
#include "mc125/world/minecart.h"

#include <gtest/gtest.h>

using namespace mc125::world;

TEST(MinecartTest, PoweredRailBoostsAndUnpoweredBrakes) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();

    // Powered rail facing X (orient=1, powered bit=0x08 -> meta=0x09)
    w.set_block(4, 4, 4, block_powered_rail, 0x09U);
    minecart_entity cart;
    cart.x = 4.5;
    cart.y = 4.1;
    cart.z = 4.5;
    tick_minecart(cart, w);
    EXPECT_TRUE(cart.on_rail);
    EXPECT_GT(cart.vx, 0.0);

    // Unpowered powered rail brakes moving cart.
    w.set_block(4, 4, 4, block_powered_rail, 0x01U);
    cart.x = 4.5;
    cart.vx = 0.2;
    const double initial_vx = cart.vx;
    tick_minecart(cart, w);
    EXPECT_LT(cart.vx, initial_vx);
}

TEST(MinecartTest, OffRailFallsWithGravityAndStopsOnFloor) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();

    minecart_entity cart;
    cart.x = 4.5;
    cart.y = 7.0;
    cart.z = 4.5;
    for (int i = 0; i < 20; ++i) {
        tick_minecart(cart, w);
    }
    EXPECT_FALSE(cart.on_rail);
    EXPECT_LE(cart.y, 4.1);
}

TEST(MinecartTest, BoatFloatsInWaterAndRespondsToThrust) {
    local_world lw;
    lw.generate_flat_chunk(0, 0);
    auto& w = lw.world();
    w.set_block(6, 5, 6, 9U, 0U);

    boat_entity boat;
    boat.x = 6.5;
    boat.y = 5.2;
    boat.z = 6.5;
    tick_boat(boat, w, 1.0, 0.0);
    EXPECT_TRUE(boat.in_water);
    EXPECT_GT(boat.vy, 0.0);
    EXPECT_GT(boat.vx, 0.0);
}
