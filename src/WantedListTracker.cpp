#include "../include/WantedListTracker.h"

#include <algorithm>
#include <charconv>
#include <cctype>
#include <string_view>

namespace keybinder {
namespace {
std::string Lower(std::string value) {
    for (char& ch : value) if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
    return value;
}

std::string Normalize(const std::string& input) {
    if (input.size() > 1024) return {};
    std::string text;
    for (std::size_t at = 0; at < input.size();) {
        if (input[at] == '{') {
            const auto end = input.find('}', at + 1);
            if (end != std::string::npos && (end - at == 7 || end - at == 9)
                && std::all_of(input.begin() + at + 1, input.begin() + end,
                    [](unsigned char ch) { return std::isxdigit(ch) != 0; })) {
                at = end + 1;
                continue;
            }
        }
        const unsigned char ch = static_cast<unsigned char>(input[at++]);
        if (ch == 0 || ch == '\r' || ch == '\n' || ch < 0x20 || ch == 0x7f) return {};
        text.push_back(static_cast<char>(ch));
    }
    const auto first = text.find_first_not_of(' ');
    if (first == std::string::npos) return {};
    text = text.substr(first, text.find_last_not_of(' ') - first + 1);
    if (text.size() >= 11 && text[0] == '[' && text[3] == ':' && text[6] == ':'
        && text[9] == ']' && text[10] == ' ') {
        for (int at : {1, 2, 4, 5, 7, 8}) if (text[at] < '0' || text[at] > '9') return {};
        text.erase(0, 11);
    }
    return text;
}

bool ValidName(const std::string& name) {
    if (name.empty() || name.size() > 24) return false;
    for (unsigned char ch : name) {
        if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9'))
            && ch != '_' && ch != '[' && ch != ']' && ch != '('
            && ch != ')' && ch != '.' && ch != '$' && ch != '@' && ch != '=' && ch != '-') return false;
    }
    return true;
}

bool NumberThen(std::string_view& input, const std::string_view suffix, int& result) {
    const char* first = input.data();
    const char* last = first + input.size();
    if (first == last || *first < '0' || *first > '9') return false;
    const auto parsed = std::from_chars(first, last, result);
    if (parsed.ec != std::errc{} || parsed.ptr == first || result < 0) return false;
    const auto consumed = static_cast<std::size_t>(parsed.ptr - first);
    if (input.substr(consumed, suffix.size()) != suffix) return false;
    input.remove_prefix(consumed + suffix.size());
    return true;
}
} // namespace

bool WantedListTracker::IsListHeader(const std::string& text) {
    return Lower(Normalize(text)) == "** wantedliste **";
}

std::optional<WantedRecord> WantedListTracker::ParseWantedRow(const std::string& input) {
    const std::string text = Normalize(input);
    constexpr std::string_view separator = " - Level ";
    const auto at = text.find(separator);
    if (at == std::string::npos) return {};
    WantedRecord record;
    record.name = text.substr(0, at);
    if (!ValidName(record.name)) return {};
    std::string_view value(text.data() + at + separator.size(), text.size() - at - separator.size());
    if (!NumberThen(value, " (", record.level)) return {};
    const auto pointsBegin = value;
    if (!NumberThen(value, " Wantedpunkte, ", record.points)) {
        value = pointsBegin;
        if (!NumberThen(value, " Wantedpunkt, ", record.points)) return {};
    }
    const auto crimesBegin = value;
    if (!NumberThen(value, " Taten)", record.crimes)) {
        value = crimesBegin;
        if (!NumberThen(value, " Tat)", record.crimes)) return {};
    }
    if (!value.empty()) return {};
    return record;
}

bool WantedListTracker::IsEmptyListLine(const std::string& input) {
    auto text = Lower(Normalize(input));
    if (text.rfind("info: ", 0) == 0) text.erase(0, 6);
    for (const auto* expected : {"es werden keine spieler gesucht.",
        "es werden derzeit keine spieler gesucht.", "es gibt keine gesuchten spieler.",
        "es gibt derzeit keine gesuchten spieler.", "es gibt aktuell keine gesuchten spieler.",
        "es sind keine gesuchten spieler online.", "keine gesuchten spieler online.",
        "keine spieler haben wanteds.", "die wantedliste ist leer."})
        if (text == expected) return true;
    return false;
}

bool WantedListTracker::IsWantedListLine(const std::string& text) {
    return IsListHeader(text) || ParseWantedRow(text).has_value() || IsEmptyListLine(text);
}

void WantedListTracker::SetSession(const std::string& identity) {
    if (identity == session_) return;
    Reset();
    session_ = identity;
}

void WantedListTracker::Reset() {
    session_.clear(); records_.clear(); collecting_ = hasList_ = awaitingFirstRow_ = false;
    startedAt_ = updatedAt_ = {};
    ++revision_;
}

bool WantedListTracker::ObserveServerChat(const std::string& text, Clock::time_point now) {
    if (session_.empty()) return false;
    if (IsListHeader(text)) {
        collecting_ = awaitingFirstRow_ = true; startedAt_ = now;
        return true;
    }
    if (IsEmptyListLine(text)) {
        records_.clear(); hasList_ = true; updatedAt_ = now; collecting_ = awaitingFirstRow_ = false;
        ++revision_;
        return true;
    }
    if (!collecting_ || now < startedAt_ || now - startedAt_ > kResponseWindow) {
        collecting_ = false;
        return false;
    }
    const auto record = ParseWantedRow(text);
    if (!record) return false;
    if (awaitingFirstRow_) {
        records_.clear();
        awaitingFirstRow_ = false;
        hasList_ = true;
    }
    const auto normalized = Lower(record->name);
    const auto found = std::find_if(records_.begin(), records_.end(), [&](const auto& old) {
        return Lower(old.name) == normalized;
    });
    if (found != records_.end()) *found = *record;
    else if (records_.size() < 1004) records_.push_back(*record);
    else return false;
    updatedAt_ = now;
    ++revision_;
    return true;
}

bool WantedListTracker::IsLive(Clock::time_point now) const {
    return hasList_ && now >= updatedAt_ && now - updatedAt_ <= kLiveAge;
}
bool WantedListTracker::IsUsable(Clock::time_point now) const {
    return hasList_ && now >= updatedAt_ && now - updatedAt_ <= kUsableAge;
}
} // namespace keybinder
