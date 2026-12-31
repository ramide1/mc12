#include "mc125/ui/chat.h"

#include <gtest/gtest.h>

using namespace mc125::ui;

TEST(ChatTest, StripsSectionFormattingAndCapsLength) {
    EXPECT_EQ(chat_manager::strip_formatting_codes("\xC2\xA7" "aHello \xC2\xA7" "cWorld"), "Hello World");
    EXPECT_EQ(chat_manager::sanitize_outgoing(std::string(150U, 'x')).size(), 100U);

    chat_manager cm;
    for (int i = 0; i < 120; ++i) {
        cm.push_message("msg");
    }
    EXPECT_EQ(cm.size(), chat_manager::max_history);
}
