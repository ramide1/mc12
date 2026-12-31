#include <filesystem>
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

TEST(UiControllerTest, OptionsTxtServersDatWorldScanAndContainers) {
    using namespace mc125::ui;
    const std::string opt_path = "/tmp/mc125_v2_options.txt";
    const std::string srv_path = "/tmp/mc125_v2_servers.dat";
    const std::string worlds_dir = "/tmp/mc125_v2_worlds";
    std::filesystem::remove_all(worlds_dir);
    std::filesystem::create_directories(worlds_dir + "/Survival");
    std::filesystem::create_directories(worlds_dir + "/Alpha");

    game_options out;
    out.music = 0.25F;
    out.sound = 0.75F;
    out.invert_y_mouse = true;
    out.mouse_sensitivity = 0.6F;
    out.view_distance = 2;
    out.fov = 0.5F;
    out.smooth_lighting = false;
    out.gui_scale = 2;
    ASSERT_TRUE(save_options_txt(opt_path, out));

    game_options in;
    ASSERT_TRUE(load_options_txt(opt_path, in));
    EXPECT_FLOAT_EQ(in.music, 0.25F);
    EXPECT_FLOAT_EQ(in.sound, 0.75F);
    EXPECT_TRUE(in.invert_y_mouse);
    EXPECT_EQ(in.view_distance, 2);
    EXPECT_FALSE(in.smooth_lighting);
    EXPECT_EQ(in.gui_scale, 2);

    const std::vector<server_entry> srvs{
        {"Localhost", "127.0.0.1:25565"},
        {"Vanilla", "play.example.org"},
    };
    ASSERT_TRUE(save_servers_dat(srv_path, srvs));
    std::vector<server_entry> loaded_srvs;
    ASSERT_TRUE(load_servers_dat(srv_path, loaded_srvs));
    ASSERT_EQ(loaded_srvs.size(), 2U);
    EXPECT_EQ(loaded_srvs[0].name, "Localhost");
    EXPECT_EQ(loaded_srvs[1].ip, "play.example.org");

    const auto worlds = scan_world_directories(worlds_dir);
    ASSERT_EQ(worlds.size(), 2U);
    EXPECT_EQ(worlds[0], "Alpha");
    EXPECT_EQ(worlds[1], "Survival");

    EXPECT_EQ(container_slot_count(container_kind::crafting), 10);
    EXPECT_EQ(container_slot_count(container_kind::furnace), 3);
    EXPECT_EQ(container_slot_count(container_kind::chest), 27);
    EXPECT_EQ(container_slot_count(container_kind::enchanting), 1);
    EXPECT_EQ(container_slot_count(container_kind::brewing), 4);

    std::filesystem::remove(opt_path);
    std::filesystem::remove(srv_path);
    std::filesystem::remove_all(worlds_dir);
}
