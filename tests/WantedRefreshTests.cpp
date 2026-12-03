#include "../include/WantedRefresh.h"
#include <cstdio>
#include <limits>

namespace {
int checks = 0, failures = 0;
#define CHECK(value) do { ++checks; if (!(value)) { ++failures; std::printf("[FAIL] WantedRefresh: %s (line %d)\n", #value, __LINE__); } } while (0)
const char* header = "** Wantedliste **";
const char* row = "SchweineBacke - Level 4 (40 Wantedpunkte, 3 Taten)";

keybinder::WantedRefreshContext Ready() {
    keybinder::WantedRefreshContext context;
    context.session = "127.0.0.1:7777/PoliceOfficer";
    context.enabled = context.policeAllowed = context.connected = context.localActive = context.detailsNeeded = true;
    return context;
}

void EligibilityNeverSendsWithoutAllRequiredConditions() {
    for (int guard = 0; guard < 7; ++guard) {
        keybinder::WantedRefresh refresh;
        auto context = Ready();
        switch (guard) {
        case 0: context.enabled = false; break;
        case 1: context.policeAllowed = false; break;
        case 2: context.connected = false; break;
        case 3: context.localActive = false; break;
        case 4: context.detailsNeeded = false; break;
        case 5: context.busy = true; break;
        case 6: context.session.clear(); break;
        }
        CHECK(!refresh.Update(context, 1000));
        CHECK(!refresh.IsPending());
        CHECK(refresh.ShouldDisplay(header, true, 1001));
    }
}

void OnlyTheOwnTrustedResponseIsHiddenForABoundedWindow() {
    keybinder::WantedRefresh refresh;
    auto context = Ready();
    CHECK(refresh.Update(context, 1000));
    CHECK(refresh.IsPending());
    CHECK(refresh.ShouldDisplay(row, true, 1001)); // Header is required.
    CHECK(refresh.ShouldDisplay(header, false, 1002)); // Player/local prefix cannot arm hiding.
    CHECK(refresh.ShouldDisplay(row, true, 1003));
    CHECK(!refresh.ShouldDisplay("{FFFFFF}[18:01:02] ** Wantedliste **", true, 1004));
    CHECK(!refresh.ShouldDisplay(row, true, 1005));
    CHECK(!refresh.ShouldDisplay("GebriL - Level 0 (6 Wantedpunkte, 1 Taten)", true, 1006));
    CHECK(refresh.ShouldDisplay(row, false, 1007));
    CHECK(refresh.ShouldDisplay("Officer sagt: ** Wantedliste **", true, 1008));
    CHECK(refresh.ShouldDisplay("/r SchweineBacke - Level 4 (40 Wantedpunkte, 3 Taten)", true, 1009));
    CHECK(refresh.ShouldDisplay("INFO: Du hast deinen Dienst angetreten.", true, 1010));
    CHECK(refresh.ShouldDisplay("FEHLER: Du bist nicht im Dienst.", true, 1011));
    CHECK(refresh.ShouldDisplay(row, true, 4000));
    CHECK(!refresh.IsPending());
    CHECK(!refresh.Update(context, keybinder::WantedRefresh::kIntervalMs + 999));
    CHECK(refresh.Update(context, keybinder::WantedRefresh::kIntervalMs + 1000));
    refresh.CancelRequest();
    CHECK(refresh.ShouldDisplay(header, true, keybinder::WantedRefresh::kIntervalMs + 1001));
}

void ManualCommandsAlwaysKeepTheirVisibleListAndDeferAutomaticRequests() {
    keybinder::WantedRefresh refresh;
    const auto context = Ready();
    CHECK(refresh.Update(context, 1000));
    refresh.ObserveManualCommand("/wanteds_extra", 1001);
    CHECK(refresh.IsPending());
    refresh.ObserveManualCommand("  /WaNtEdS  ", 1002);
    CHECK(!refresh.IsPending());
    CHECK(refresh.ShouldDisplay(header, true, 1003));
    CHECK(refresh.ShouldDisplay(row, true, 1004));
    const unsigned long manual = 1002;
    CHECK(!refresh.Update(context, manual + keybinder::WantedRefresh::kIntervalMs - 1));
    CHECK(refresh.Update(context, manual + keybinder::WantedRefresh::kIntervalMs));
    CHECK(!refresh.ShouldDisplay(header, true, manual + keybinder::WantedRefresh::kIntervalMs + 1));
    refresh.ObserveManualCommand("/wanteds", manual + keybinder::WantedRefresh::kIntervalMs + 2);
    CHECK(refresh.ShouldDisplay(row, true, manual + keybinder::WantedRefresh::kIntervalMs + 3));
    CHECK(!refresh.IsPending());
}

void FailedRequestsBackOffWithoutHidingErrorsOrFloodingTheServer() {
    keybinder::WantedRefresh refresh;
    auto context = Ready();
    CHECK(refresh.Update(context, 1000));
    CHECK(refresh.ShouldDisplay("FEHLER: Keine Berechtigung.", true, 1001));
    CHECK(!refresh.Update(context, 4000));
    CHECK(!refresh.IsPending());
    CHECK(!refresh.Update(context, 21000));
    CHECK(!refresh.Update(context, 120999));
    CHECK(refresh.Update(context, 121000));
    context.enabled = false;
    CHECK(!refresh.Update(context, 121001));
    CHECK(refresh.ShouldDisplay(header, true, 121002));
    context.enabled = true;
    CHECK(!refresh.Update(context, 121003)); // Toggle cannot evade the retry interval.
    CHECK(refresh.Update(context, 141000));
}

void RoleSessionAndCounterWrapDoNotReplayAnAutomaticResponse() {
    keybinder::WantedRefresh refresh;
    auto context = Ready();
    CHECK(refresh.Update(context, 1000));
    context.policeAllowed = false;
    CHECK(!refresh.Update(context, 1001));
    CHECK(refresh.ShouldDisplay(header, true, 1002));
    context.policeAllowed = true;
    CHECK(!refresh.Update(context, 1003));
    context.session = "127.0.0.1:7778/OtherOfficer";
    CHECK(refresh.Update(context, 1004));
    context.connected = false;
    CHECK(!refresh.Update(context, 1005));
    CHECK(refresh.ShouldDisplay(row, true, 1006));
    context.connected = true;
    CHECK(refresh.Update(context, 1007));
    refresh.Reset();
    const unsigned long start = (std::numeric_limits<unsigned long>::max)() - 999;
    CHECK(refresh.Update(context, start));
    CHECK(!refresh.ShouldDisplay(header, true, start + 1));
    CHECK(!refresh.Update(context, start + keybinder::WantedRefresh::kIntervalMs - 1));
    CHECK(refresh.Update(context, start + keybinder::WantedRefresh::kIntervalMs));
}
} // namespace

int RunWantedRefreshTests() {
    checks = failures = 0;
    EligibilityNeverSendsWithoutAllRequiredConditions();
    OnlyTheOwnTrustedResponseIsHiddenForABoundedWindow();
    ManualCommandsAlwaysKeepTheirVisibleListAndDeferAutomaticRequests();
    FailedRequestsBackOffWithoutHidingErrorsOrFloodingTheServer();
    RoleSessionAndCounterWrapDoNotReplayAnAutomaticResponse();
    std::printf("WantedRefreshTests: %d checks, %d failures\n", checks, failures);
    return failures;
}
