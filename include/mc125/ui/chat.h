#pragma once

#include <cstddef>
#include <deque>
#include <string>
#include <string_view>

namespace mc125::ui {

// Vanilla MC 1.2.5 chat history buffer and outbound message sanitization.
class chat_manager {
public:
    static constexpr std::size_t max_history = 100U;
    static constexpr std::size_t max_outgoing_length = 100U;

    // Strips legacy Minecraft '§x' formatting codes (UTF-8 0xC2 0xA7 or raw 0xA7).
    [[nodiscard]] static std::string strip_formatting_codes(std::string_view input);

    // Truncates outbound chat to MC 1.2.5 100-char limit.
    [[nodiscard]] static std::string sanitize_outgoing(std::string_view input);

    void push_message(std::string_view text);
    [[nodiscard]] const std::deque<std::string>& history() const noexcept { return history_; }
    [[nodiscard]] std::size_t size() const noexcept { return history_.size(); }
    void clear() noexcept { history_.clear(); }

private:
    std::deque<std::string> history_;
};

}  // namespace mc125::ui
