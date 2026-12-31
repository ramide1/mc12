#include "mc125/ui/ui_controller.h"

#include <gtest/gtest.h>

using namespace mc125::ui;

TEST(UiControllerTest, LayoutButtonsAndApplyMenuActions) {
    screen_manager screens(screen_kind::title);
    const auto buttons = layout_screen_buttons(screens.current(), 854.0F, 480.0F);
    ASSERT_EQ(buttons.size(), 3U);
    EXPECT_TRUE(buttons[0].hit_test(427.0F, buttons[0].y + 10.0F));
    EXPECT_FALSE(buttons[0].hit_test(10.0F, 10.0F));

    apply_menu_action(screens, buttons[0].action);
    EXPECT_EQ(screens.current(), screen_kind::world_select);

    screens.enter_game();
    screens.toggle_pause();
    const auto paused_btns = layout_screen_buttons(screens.current(), 854.0F, 480.0F);
    ASSERT_EQ(paused_btns.size(), 3U);
    apply_menu_action(screens, menu_action::options);
    EXPECT_EQ(screens.current(), screen_kind::options);
    apply_menu_action(screens, menu_action::back);
    EXPECT_EQ(screens.current(), screen_kind::paused);
    apply_menu_action(screens, menu_action::resume);
    EXPECT_EQ(screens.current(), screen_kind::playing);
}

TEST(UiControllerTest, ChatInputTypesBackspacesAndSubmitsSanitized) {
    chat_manager chat;
    chat_input input;
    input.open();
    ASSERT_TRUE(input.is_open());
    for (char ch : std::string("Hola mundo!")) {
        input.type_char(ch);
    }
    input.type_char('\n');  // control char ignored
    input.backspace();
    EXPECT_EQ(input.text(), "Hola mundo");

    const auto sent = input.submit(chat);
    ASSERT_TRUE(sent.has_value());
    EXPECT_EQ(*sent, "Hola mundo");
    EXPECT_FALSE(input.is_open());
    ASSERT_EQ(chat.size(), 1U);
    EXPECT_EQ(chat.history().front(), "Hola mundo");
}

TEST(UiControllerTest, InventoryHitTestAndWindowClickPacket0x66) {
    const auto hotbar_slot0 = hit_test_inventory_slot(10.0F, 3.0F * 36.0F + 10.0F, 0.0F, 0.0F, 36.0F);
    ASSERT_TRUE(hotbar_slot0.has_value());
    EXPECT_EQ(*hotbar_slot0, 0);

    const auto main_slot9 = hit_test_inventory_slot(10.0F, 10.0F, 0.0F, 0.0F, 36.0F);
    ASSERT_TRUE(main_slot9.has_value());
    EXPECT_EQ(*main_slot9, 9);

    EXPECT_FALSE(hit_test_inventory_slot(-5.0F, 10.0F, 0.0F, 0.0F, 36.0F).has_value());

    const auto pkt = build_window_click_packet(0, *main_slot9, false, true, 7, 4, 16, 0);
    EXPECT_EQ(pkt.window_id, 0);
    EXPECT_EQ(pkt.slot, 9);
    EXPECT_TRUE(pkt.shift);
    EXPECT_EQ(pkt.action_number, 7);
    const auto encoded = mc125::protocol::encode_window_click(pkt);
    ASSERT_TRUE(encoded.has_value());
    ASSERT_FALSE(encoded->empty());
    EXPECT_EQ((*encoded)[0], 0x66U);
}
