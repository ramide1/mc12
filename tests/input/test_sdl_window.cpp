#include "mc125/platform/sdl_window.h"

#include <gtest/gtest.h>

TEST(SdlWindowTest, ParseRenderScaleClampsAndFallsBack) {
    using mc125::platform::parse_render_scale;
    EXPECT_FLOAT_EQ(parse_render_scale(""), 1.0F);
    EXPECT_FLOAT_EQ(parse_render_scale("invalid"), 1.0F);
    EXPECT_FLOAT_EQ(parse_render_scale("0.2"), 0.5F);
    EXPECT_FLOAT_EQ(parse_render_scale("1.5"), 1.0F);
    EXPECT_FLOAT_EQ(parse_render_scale("0.75"), 0.75F);
}

TEST(SdlWindowTest, DefaultStateAndSafeDestroy) {
    mc125::platform::sdl_window win;
    EXPECT_FALSE(win.should_close());
    EXPECT_TRUE(win.is_focused());
    EXPECT_EQ(win.gl_major(), 0);
    EXPECT_EQ(win.gl_minor(), 0);
    EXPECT_FALSE(win.has_controller());
    win.destroy();
    EXPECT_EQ(win.drawable_width(), 0);
}
