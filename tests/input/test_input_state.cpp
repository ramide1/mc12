#include "mc125/input/input_state.h"

#include <gtest/gtest.h>

namespace {

using mc125::input::input_state;

TEST(InputStateTest, DeadzoneAndMergeClampCorrectly) {
    EXPECT_FLOAT_EQ(input_state::apply_deadzone(0.10F), 0.0F);
    EXPECT_FLOAT_EQ(input_state::apply_deadzone(-0.14F), 0.0F);
    EXPECT_GT(input_state::apply_deadzone(0.50F), 0.0F);

    input_state state;
    state.move_forward = 1.0F;
    state.merge_gamepad(0.0F, -1.0F, 0.5F, 0.0F, true, false, false, true);
    EXPECT_FLOAT_EQ(state.move_forward, 1.0F);  // clamped
    EXPECT_GT(state.look_yaw_delta, 0.0F);
    EXPECT_TRUE(state.jump);
    EXPECT_TRUE(state.secondary_action);
}

TEST(InputStateTest, HotbarDefaultsUnchanged) {
    input_state state;
    EXPECT_EQ(state.hotbar_slot, -1);
    EXPECT_EQ(state.hotbar_scroll, 0);
    EXPECT_FLOAT_EQ(state.look_yaw_delta, 0.0F);
    EXPECT_FLOAT_EQ(state.look_pitch_delta, 0.0F);
}

}  // namespace
