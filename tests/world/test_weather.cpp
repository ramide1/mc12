#include "mc125/world/weather.h"

#include <gtest/gtest.h>

using namespace mc125::world;

TEST(WeatherTest, RampsRainStrengthFromStatePackets) {
    weather_state ws;
    EXPECT_FLOAT_EQ(ws.rain_strength, 0.0F);

    ws.apply_state_packet(1);  // begin rain
    for (int i = 0; i < 120; ++i) {
        ws.tick();
    }
    EXPECT_FLOAT_EQ(ws.rain_strength, 1.0F);
    EXPECT_NEAR(ws.sky_darken_factor(), 0.35F, 0.001F);

    ws.apply_state_packet(2);  // end rain
    for (int i = 0; i < 120; ++i) {
        ws.tick();
    }
    EXPECT_FLOAT_EQ(ws.rain_strength, 0.0F);
}
