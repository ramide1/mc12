#include "mc125/ui/screens.h"

#include <gtest/gtest.h>

using namespace mc125::ui;

TEST(ScreensTest, NavigatesTitlePauseOptionsAndDeathStates) {
    screen_manager sm;
    EXPECT_EQ(sm.current(), screen_kind::title);
    EXPECT_FALSE(sm.captures_cursor());

    sm.open_world_select();
    EXPECT_EQ(sm.current(), screen_kind::world_select);
    sm.back();
    EXPECT_EQ(sm.current(), screen_kind::title);

    sm.enter_game();
    EXPECT_TRUE(sm.captures_cursor());
    EXPECT_FALSE(sm.is_paused());

    sm.toggle_pause();
    EXPECT_EQ(sm.current(), screen_kind::paused);
    EXPECT_TRUE(sm.is_paused());
    sm.open_options();
    EXPECT_EQ(sm.current(), screen_kind::options);
    sm.back();
    EXPECT_EQ(sm.current(), screen_kind::paused);
    sm.toggle_pause();
    EXPECT_EQ(sm.current(), screen_kind::playing);

    sm.on_player_died();
    EXPECT_EQ(sm.current(), screen_kind::dead);
    sm.respawn();
    EXPECT_EQ(sm.current(), screen_kind::playing);
}
