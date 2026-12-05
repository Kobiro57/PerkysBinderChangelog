#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace keybinder {

struct WantedRecord {
    std::string name;
    int level = 0;
    int points = 0;
    int crimes = 0;
};

// The caller admits only actual server chat. A list heading and short response
// window additionally prevent an unrelated matching text from updating the list.
class WantedListTracker {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr auto kResponseWindow = std::chrono::seconds(8);
    static constexpr auto kLiveAge = std::chrono::seconds(20);
    static constexpr auto kUsableAge = std::chrono::seconds(60);

    static bool IsListHeader(const std::string& text);
    static std::optional<WantedRecord> ParseWantedRow(const std::string& text);
    static bool IsEmptyListLine(const std::string& text);
    static bool IsWantedListLine(const std::string& text);

    void SetSession(const std::string& identity);
    void Reset();
    bool ObserveServerChat(const std::string& text, Clock::time_point now = Clock::now());
    bool HasList() const { return hasList_; }
    bool IsLive(Clock::time_point now) const;
    bool IsUsable(Clock::time_point now) const;
    const std::vector<WantedRecord>& Records() const { return records_; }
    Clock::time_point UpdatedAt() const { return updatedAt_; }
    std::uint64_t Revision() const { return revision_; }

private:
    std::string session_;
    std::vector<WantedRecord> records_;
    Clock::time_point startedAt_{}, updatedAt_{};
    bool collecting_ = false;
    bool awaitingFirstRow_ = false;
    bool hasList_ = false;
    std::uint64_t revision_ = 0;
};

} // namespace keybinder
