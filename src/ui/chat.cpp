#include "mc125/ui/chat.h"

namespace mc125::ui {

std::string chat_manager::strip_formatting_codes(std::string_view input) {
    std::string out;
    out.reserve(input.size());
    for (std::size_t i = 0; i < input.size(); ++i) {
        const auto c = static_cast<unsigned char>(input[i]);
        if (c == 0xC2U && i + 1 < input.size() &&
            static_cast<unsigned char>(input[i + 1]) == 0xA7U) {
            i += 2;  // skip UTF-8 '§' + code char
            continue;
        }
        if (c == 0xA7U) {
            i += 1;  // skip single-byte '§' + code char
            continue;
        }
        out.push_back(input[i]);
    }
    return out;
}

std::string chat_manager::sanitize_outgoing(std::string_view input) {
    const std::size_t n = input.size() < max_outgoing_length ? input.size() : max_outgoing_length;
    return std::string(input.substr(0, n));
}

void chat_manager::push_message(std::string_view text) {
    if (history_.size() >= max_history) {
        history_.pop_front();
    }
    history_.push_back(strip_formatting_codes(text));
}

}  // namespace mc125::ui
