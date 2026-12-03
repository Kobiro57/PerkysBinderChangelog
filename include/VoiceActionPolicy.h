#pragma once

#include "Action.h"

#include <charconv>
#include <string>
#include <string_view>
#include <vector>

namespace keybinder {

// Voice authorization never permits a key simulation or arbitrary commands.
// This policy is deliberately stricter than manual bindings: every action must
// be safe before any part of the binding is queued.
inline bool IsVoiceActionAllowed(const Action& action) {
    const std::string& data = action.data;
    if (data.size() > 1024 || data.find_first_of("\r\n\t") != std::string::npos
        || data.find('\0') != std::string::npos) return false;
    for (unsigned char ch : data) if (ch < 0x20 || ch == 0x7f) return false;
    if (action.type == ActionType::KeyPress) return false;
    if (action.type == ActionType::Delay) {
        if (data.empty()) return false;
        unsigned value = 0;
        const auto result = std::from_chars(data.data(), data.data() + data.size(), value);
        return result.ec == std::errc{} && result.ptr == data.data() + data.size() && value <= 60000;
    }
    if (data.empty() || data.find_first_of("{}") != std::string::npos) return false;
    const auto first = data.find_first_not_of(' ');
    if (first == std::string::npos) return false;
    if (action.type == ActionType::Chat) return data[first] != '/';
    if (action.type != ActionType::Command || first != 0) return false;

    const std::string_view text(data);
    const std::size_t commandBegin = text[0] == '/' ? 1 : 0;
    if (commandBegin == text.size()) return false;
    const auto space = text.find(' ', commandBegin);
    const auto end = space == std::string_view::npos ? text.size() : space;
    std::string command(text.substr(commandBegin, end - commandBegin));
    for (char& ch : command) {
        if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
        else if (ch < 'a' || ch > 'z') return false;
    }
    const auto argument = space == std::string_view::npos ? std::string_view{} : text.substr(space + 1);
    if (argument.find('/') != std::string_view::npos) return false;
    if (command == "stats" || command == "oldstats" || command == "jobskills"
        || command == "gpslist" || command == "gps") {
        return argument.find_first_not_of(' ') == std::string_view::npos;
    }
    if (command == "f" || command == "r" || command == "d"
        || command == "me" || command == "do" || command == "b" || command == "s") {
        return argument.find_first_not_of(' ') != std::string_view::npos;
    }
    return false;
}

inline bool AreVoiceActionsAllowed(const std::vector<Action>& actions) {
    if (actions.empty()) return false;
    for (const auto& action : actions) if (!IsVoiceActionAllowed(action)) return false;
    return true;
}

} // namespace keybinder
