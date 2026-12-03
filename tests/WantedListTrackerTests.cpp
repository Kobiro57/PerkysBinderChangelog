#include "../include/WantedListTracker.h"
#include <chrono>
#include <cstdio>
#include <string>

namespace {
int checks = 0, failures = 0;
#define CHECK(value) do { ++checks; if (!(value)) { ++failures; std::printf("[FAIL] WantedListTracker: %s (line %d)\n", #value, __LINE__); } } while (0)
using Tracker = keybinder::WantedListTracker;
using namespace std::chrono_literals;
const auto begin = Tracker::Clock::time_point{} + 1000s;
const char* first = "SchweineBacke - Level 4 (40 Wantedpunkte, 3 Taten)";
const char* second = "GebriL - Level 0 (6 Wantedpunkte, 1 Taten)";

void ParsesTheActualScreenshotAndPreservesZeroLevel() {
    const auto high = Tracker::ParseWantedRow(first);
    CHECK(high && high->name == "SchweineBacke" && high->level == 4 && high->points == 40 && high->crimes == 3);
    const auto low = Tracker::ParseWantedRow(second);
    CHECK(low && low->name == "GebriL" && low->level == 0 && low->points == 6 && low->crimes == 1);
    const auto colored = Tracker::ParseWantedRow("[17:53:18] {FFFF00}GebriL - {FFFFFF}Level 0 (6 Wantedpunkte, 1 Tat)");
    CHECK(colored && colored->level == 0 && colored->points == 6 && colored->crimes == 1);
    const auto singular = Tracker::ParseWantedRow("[RCB]Member - Level 0 (1 Wantedpunkt, 1 Tat)");
    CHECK(singular && singular->name == "[RCB]Member" && singular->points == 1);
    CHECK(Tracker::IsListHeader("[17:53:18] {33CCFF}** Wantedliste **"));
    CHECK(Tracker::IsListHeader(" ** WANTEDLISTE ** "));
    CHECK(Tracker::IsWantedListLine(first));
    CHECK(Tracker::IsWantedListLine("INFO: Es gibt keine gesuchten Spieler."));
    CHECK(Tracker::IsEmptyListLine("Die Wantedliste ist leer."));
}

void RejectsUnrelatedChatMalformedCountsAndForgedEnvelopes() {
    for (const std::string bad : {
        "OtherPlayer sagt: SchweineBacke - Level 4 (40 Wantedpunkte, 3 Taten)",
        "/r SchweineBacke - Level 4 (40 Wantedpunkte, 3 Taten)",
        "[Funk] SchweineBacke - Level 4 (40 Wantedpunkte, 3 Taten)",
        "Name with spaces - Level 4 (40 Wantedpunkte, 3 Taten)",
        "AAAAAAAAAAAAAAAAAAAAAAAAA - Level 4 (40 Wantedpunkte, 3 Taten)",
        "Name - Level -1 (40 Wantedpunkte, 3 Taten)",
        "Name - Level -0 (40 Wantedpunkte, 3 Taten)",
        "Name - Level 4 (-1 Wantedpunkte, 3 Taten)",
        "Name - Level 4 (40 Wantedpunkte, -1 Taten)",
        "Name - Level 999999999999 (40 Wantedpunkte, 3 Taten)",
        "Name - Level 4 (999999999999 Wantedpunkte, 3 Taten)",
        "Name - Level 4 (40 Wantedpunkte, 999999999999 Taten)",
        "Name - Level 4 (40 Wantedpunkte, 3 Taten) says: hello",
        "Name - Level 4 (40 Wantedpunkte, 3 Taten)\n/r injected",
        "Name - Level 4 (40 Wantedpunkte, 3 Taten", "Name - 40",
        "Name - Level 4 (40 Wantedpunkte)", "Name - Level 4 (40 Wantedpunkte, ? Taten)"}) {
        CHECK(!Tracker::ParseWantedRow(bad));
        CHECK(!Tracker::IsWantedListLine(bad));
    }
    CHECK(!Tracker::IsListHeader("Player: ** Wantedliste **"));
    CHECK(!Tracker::IsEmptyListLine("OtherPlayer: Es gibt keine gesuchten Spieler."));
    CHECK(!Tracker::IsWantedListLine("FEHLER: Du bist kein Polizist."));
}

void FullListsReplacePreviousResultsWithinBoundedOwnSessionContext() {
    Tracker tracker;
    CHECK(!tracker.ObserveServerChat("** Wantedliste **", begin));
    tracker.SetSession("127.0.0.1:7777/officer");
    CHECK(!tracker.ObserveServerChat(first, begin));
    CHECK(tracker.ObserveServerChat("** Wantedliste **", begin));
    CHECK(!tracker.HasList() && tracker.Records().empty());
    CHECK(tracker.ObserveServerChat(first, begin + 1ms));
    CHECK(!tracker.ObserveServerChat("INFO: Normale Servermeldung.", begin + 2ms));
    CHECK(tracker.ObserveServerChat(second, begin + 3ms));
    CHECK(tracker.Records().size() == 2);
    CHECK(tracker.ObserveServerChat("gEbRiL - Level 1 (12 Wantedpunkte, 2 Taten)", begin + 4ms));
    CHECK(tracker.Records().size() == 2 && tracker.Records()[1].points == 12);
    tracker.SetSession("127.0.0.1:7777/officer");
    CHECK(tracker.Records().size() == 2); // Normal per-frame session refresh does not erase the list.
    CHECK(!tracker.ObserveServerChat(first, begin + Tracker::kResponseWindow + 1ms));
    CHECK(tracker.Records().size() == 2);
    CHECK(tracker.ObserveServerChat("** Wantedliste **", begin + 10s));
    CHECK(tracker.Records().size() == 2); // A heading alone is not an empty result.
    CHECK(tracker.ObserveServerChat(second, begin + 10s));
    CHECK(tracker.Records().size() == 1 && tracker.Records()[0].name == "GebriL");
    tracker.SetSession("127.0.0.1:7777/other-account");
    CHECK(!tracker.HasList() && tracker.Records().empty());
    CHECK(!tracker.ObserveServerChat(first, begin + 11s));
    CHECK(tracker.ObserveServerChat("Es werden keine Spieler gesucht.", begin + 12s));
    CHECK(tracker.IsLive(begin + 12s) && tracker.Records().empty());
    tracker.SetSession("");
    CHECK(!tracker.HasList() && !tracker.ObserveServerChat("Es werden keine Spieler gesucht.", begin + 13s));
}

void IncompleteListsDoNotEraseOrRefreshPreviousData() {
    Tracker tracker;
    tracker.SetSession("server/account");
    CHECK(tracker.ObserveServerChat("** Wantedliste **", begin));
    CHECK(!tracker.HasList());
    CHECK(tracker.ObserveServerChat(first, begin + 1ms));
    CHECK(tracker.ObserveServerChat("** Wantedliste **", begin + 10s));
    CHECK(!tracker.ObserveServerChat("Malformed row", begin + 10s));
    CHECK(tracker.Records().size() == 1 && tracker.Records()[0].name == "SchweineBacke");
    CHECK(!tracker.IsLive(begin + Tracker::kLiveAge + 2ms));
    CHECK(tracker.ObserveServerChat("Es werden keine Spieler gesucht.", begin + 21s));
    CHECK(tracker.HasList() && tracker.IsLive(begin + 21s) && tracker.Records().empty());
}

void FreshnessAndSizeLimitsNeverReplayUnboundedResults() {
    Tracker tracker;
    tracker.SetSession("server/account");
    CHECK(tracker.ObserveServerChat("** Wantedliste **", begin));
    CHECK(tracker.ObserveServerChat(first, begin));
    CHECK(!tracker.IsLive(begin - 1ms));
    CHECK(tracker.IsLive(begin + Tracker::kLiveAge));
    CHECK(!tracker.IsLive(begin + Tracker::kLiveAge + 1ms));
    CHECK(tracker.IsUsable(begin + Tracker::kUsableAge));
    CHECK(!tracker.IsUsable(begin + Tracker::kUsableAge + 1ms));
    CHECK(tracker.ObserveServerChat("** Wantedliste **", begin + 100s));
    for (int index = 0; index < 1004; ++index)
        CHECK(tracker.ObserveServerChat("Player_" + std::to_string(index) + " - Level 1 (10 Wantedpunkte, 1 Tat)", begin + 100s));
    CHECK(tracker.Records().size() == 1004);
    CHECK(!tracker.ObserveServerChat("Overflow - Level 1 (10 Wantedpunkte, 1 Tat)", begin + 100s));
    CHECK(tracker.ObserveServerChat("Player_1003 - Level 4 (40 Wantedpunkte, 4 Taten)", begin + 100s));
    CHECK(tracker.Records().size() == 1004 && tracker.Records().back().points == 40);
    tracker.Reset();
    CHECK(!tracker.HasList() && tracker.Records().empty());
}
} // namespace

int RunWantedListTrackerTests() {
    checks = failures = 0;
    ParsesTheActualScreenshotAndPreservesZeroLevel();
    RejectsUnrelatedChatMalformedCountsAndForgedEnvelopes();
    FullListsReplacePreviousResultsWithinBoundedOwnSessionContext();
    IncompleteListsDoNotEraseOrRefreshPreviousData();
    FreshnessAndSizeLimitsNeverReplayUnboundedResults();
    std::printf("WantedListTrackerTests: %d checks, %d failures\n", checks, failures);
    return failures;
}
