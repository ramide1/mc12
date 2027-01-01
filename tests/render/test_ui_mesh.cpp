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

TEST(UiMeshTest, ComputesVariableGlyphAdvancesFromAlphaColumns) {
    mc125::assets::image_rgba8 atlas;
    atlas.width = 128U;
    atlas.height = 128U;
    atlas.pixels.assign(128U * 128U * 4U, 0U);
    auto set_px = [&](std::uint32_t glyph, std::uint32_t col, std::uint32_t row) {
        const std::uint32_t x = (glyph % 16U) * 8U + col;
        const std::uint32_t y = (glyph / 16U) * 8U + row;
        atlas.pixels[(y * 128U + x) * 4U + 3U] = 255U;
    };
    set_px(static_cast<std::uint32_t>('i'), 1U, 2U);  // narrow glyph -> advance 3
    set_px(static_cast<std::uint32_t>('W'), 6U, 2U);  // wide glyph -> advance 8

    const auto m = mc125::render::compute_glyph_metrics(atlas);
    EXPECT_FLOAT_EQ(m.advances[static_cast<std::size_t>('i')], 3.0F);
    EXPECT_FLOAT_EQ(m.advances[static_cast<std::size_t>('W')], 8.0F);
    mc125::render::set_active_glyph_metrics(m);
    EXPECT_FLOAT_EQ(mc125::render::measure_text_width("iW", 1.0F), 11.0F);
    mc125::render::reset_active_glyph_metrics();
}
