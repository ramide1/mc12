#include "mc125/render/bitmap_font.h"
#include "mc125/render/ui_mesh.h"

#include <gtest/gtest.h>

using namespace mc125::render;
using namespace mc125::ui;

TEST(UiMeshTest, BitmapFontMeasuresAndStripsFormattingCodes) {
    EXPECT_FLOAT_EQ(measure_text_width("ABC", 1.0F), 18.0F);
    EXPECT_FLOAT_EQ(measure_text_width("\xC2\xA7" "aHi", 2.0F), 24.0F);

    const auto mesh = build_text_mesh("A B", 0.0F, 0.0F, 1.0F);
    // Space emits no quad -> 2 glyphs ('A', 'B')
    EXPECT_EQ(mesh.quad_count(), 2U);
}

TEST(UiMeshTest, BuildsMenuOverlayForPausedAndDeadScreens) {
    screen_manager screens(screen_kind::playing);
    EXPECT_EQ(build_menu_overlay_mesh(screens, {}, 854.0F, 480.0F).quad_count(), 0U);

    screens.toggle_pause();
    const auto btns = layout_screen_buttons(screens.current(), 854.0F, 480.0F);
    const auto pause_mesh = build_menu_overlay_mesh(screens, btns, 854.0F, 480.0F);
    EXPECT_GT(pause_mesh.quad_count(), btns.size() * 2U);

    screens.on_player_died();
    const auto dead_btns = layout_screen_buttons(screens.current(), 854.0F, 480.0F);
    const auto dead_mesh = build_menu_overlay_mesh(screens, dead_btns, 854.0F, 480.0F);
    ASSERT_FALSE(dead_mesh.vertices.empty());
    // Death screen backdrop is red-tinted
    EXPECT_GT(dead_mesh.vertices[0].r, dead_mesh.vertices[0].g);
}

TEST(UiMeshTest, BuildsChatHistoryAndInputBarOverlay) {
    chat_manager chat;
    chat_input input;
    EXPECT_EQ(build_chat_overlay_mesh(chat, input, 854.0F, 480.0F).quad_count(), 0U);

    chat.push_message("Welcome!");
    input.open();
    input.type_char('H');
    input.type_char('i');
    const auto mesh = build_chat_overlay_mesh(chat, input, 854.0F, 480.0F);
    EXPECT_GT(mesh.quad_count(), 4U);
}

TEST(UiMeshTest, SeparatesMenuBackgroundFromTextLayer) {
    mc125::ui::screen_manager screens(mc125::ui::screen_kind::title);
    const auto btns = mc125::ui::layout_screen_buttons(screens.current(), 1280.0F, 720.0F);
    const auto layers = mc125::render::build_menu_overlay_layers(screens, btns, 1280.0F, 720.0F);
    EXPECT_FALSE(layers.background.indices.empty());
    EXPECT_FALSE(layers.text.indices.empty());
}
