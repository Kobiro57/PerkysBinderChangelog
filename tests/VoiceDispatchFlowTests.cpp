#include "../include/VoiceDispatchFlow.h"
#include "../include/VoiceConfirmationLatch.h"
#include "../include/VoiceActionPolicy.h"
#include <cstdio>
#include <string>
#include <vector>

namespace {
int checks = 0, failures = 0;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; std::printf("[FAIL] VoiceDispatch: %s (%d)\n", #x, __LINE__); return; } } while (0)
using namespace keybinder;
using Kind = VoiceDispatchAction::Kind;
VoiceDispatchContext Ready() {
    VoiceDispatchContext c; c.session = "server:7777/Officer"; c.connected = c.police = true;
    c.players = {{7, "Lesch"}, {8, "KOBiRO"}}; return c;
}
VoiceDispatchDialog Catalogue() {
    return {102, 5, "Staat \xC2\xBB Wantedkatalog", "Tatbestand\tWantedpunkte\n"
        "Leichter Versto\xC3\x9F gegen die StVO\t3\nRaub\t40\nMord\t50"};
}
VoiceDispatchDialog Input() {
    return {103, 1, "Wanteds vergeben", "Grund: Raub\nWantedpunkte: {FF0000}40\n\nBitte Spieler-ID oder Name eingeben:"};
}
void ConfirmedValidRequestOnlyOnce() {
    auto c = Ready(); VoiceDispatchFlow flow; std::string error;
    CHECK(flow.Prepare(c, "Vergib Lesch Raub", "lesch", "Raub", true, 1000, 10000, error));
    CHECK(flow.PlayerId() == 7 && flow.PlayerName() == "Lesch" && flow.RemainingMs(2000) == 9000);
    CHECK(flow.OnDialog(c, Catalogue(), 1001).kind == Kind::None); // No confirmation, no server action.
    c.inputBlocked = true; CHECK(flow.Confirm(c, 1002).kind == Kind::None);
    c.inputBlocked = false; CHECK(flow.Confirm(c, 1003).kind == Kind::OpenCatalogue);
    CHECK(flow.Confirm(c, 1004).kind == Kind::None);
    const auto selected = flow.OnDialog(c, Catalogue(), 1005);
    CHECK(selected.kind == Kind::SelectOffence && selected.row == 1 && selected.dialogId == 102 && selected.input == "Raub");
    CHECK(flow.OnDialog(c, Catalogue(), 1006).kind == Kind::None);
    const auto submit = flow.OnDialog(c, Input(), 1007);
    CHECK(submit.kind == Kind::SubmitPlayer && submit.input == "7" && submit.dialogId == 103);
    CHECK(!flow.IsActive() && flow.OnDialog(c, Input(), 1008).kind == Kind::None);
}
void RejectUnsafeAndAmbiguousRequests() {
    auto c = Ready(); VoiceDispatchFlow f; std::string error;
    c.police = false; CHECK(!f.Prepare(c,"x","Lesch","Raub",true,0,10000,error)); c.police = true;
    CHECK(!f.Prepare(c,"x","Lesch","Raub",false,0,10000,error));
    CHECK(!f.Prepare(c,"x","9","Raub",true,0,10000,error));
    CHECK(!f.Prepare(c,"x","Les","Raub",true,0,10000,error));
    c.players.push_back({9,"LESCH"}); CHECK(!f.Prepare(c,"x","lesch","Raub",true,0,10000,error));
    c.players.pop_back(); CHECK(f.Prepare(c,"x","7","Raub",true,0,10000,error));
    CHECK(!f.Prepare(c,"x","8","Mord",true,0,10000,error) && f.PlayerId() == 7);
    CHECK(f.Cancel("Abbruch").kind == Kind::Cancelled && f.Cancel("Nochmals").kind == Kind::None);
}
void RejectChangedSessionPlayersOrDialogs() {
    for (int guard = 0; guard < 5; ++guard) {
        auto c = Ready(); VoiceDispatchFlow f; std::string error;
        CHECK(f.Prepare(c,"x","Lesch","Raub",true,1000,10000,error));
        if (guard == 0) c.police = false;
        if (guard == 1) c.connected = false;
        if (guard == 2) c.session = "other";
        if (guard == 3) c.players[0].second = "Different";
        if (guard == 4) c.foreground = false;
        CHECK(f.Confirm(c,1001).kind == Kind::Cancelled && !f.IsActive());
    }
    for (int guard = 0; guard < 6; ++guard) {
        auto c = Ready(); VoiceDispatchFlow f; std::string error;
        CHECK(f.Prepare(c,"x","Lesch","Raub",true,1000,10000,error));
        CHECK(f.Confirm(c,1001).kind == Kind::OpenCatalogue);
        auto dialog = Catalogue();
        if (guard == 0) dialog.caption = "Inventar";
        if (guard == 1) dialog.style = 1;
        if (guard == 2) dialog.text = "Tatbestand\tWantedpunkte\nRaub\t40\nRaub\t40";
        if (guard == 3) dialog.text = "Tatbestand\tWantedpunkte\nRaub\t40x";
        if (guard == 4) dialog.text = "Anders\tPunkte\nRaub\t40";
        if (guard == 5) dialog.text = "Tatbestand\tWantedpunkte\nAnders\t40";
        CHECK(f.OnDialog(c,dialog,1002).kind == Kind::Cancelled && !f.IsActive());
    }
    for (int guard = 0; guard < 4; ++guard) {
        auto c = Ready(); VoiceDispatchFlow f; std::string error;
        CHECK(f.Prepare(c,"x","Lesch","Raub",true,1000,10000,error));
        CHECK(f.Confirm(c,1001).kind == Kind::OpenCatalogue);
        CHECK(f.OnDialog(c,Catalogue(),1002).kind == Kind::SelectOffence);
        auto dialog = Input();
        if (guard == 0) dialog.text = "Grund: Mord\nWantedpunkte: 40\nBitte Spieler-ID oder Name eingeben:";
        if (guard == 1) dialog.text = "Grund: Raub\nWantedpunkte: 50\nBitte Spieler-ID oder Name eingeben:";
        if (guard == 2) dialog.text = "Grund: Raub\nWantedpunkte: 40\nBitte Betrag eingeben:";
        if (guard == 3) c.players[0].second = "Anderer";
        CHECK(f.OnDialog(c,dialog,1003).kind == Kind::Cancelled && !f.IsActive());
    }
}
void TimeoutAndWrap() {
    auto c = Ready(); VoiceDispatchFlow f; std::string error;
    CHECK(f.Prepare(c,"x","Lesch","Raub",true,0xFFFFFF00u,10000,error));
    CHECK(f.Update(c, 0x00000020u).kind == Kind::None);
    CHECK(f.Update(c, 0x00003000u).kind == Kind::Cancelled);
    CHECK(f.Prepare(c,"x","Lesch","Raub",true,1000,10000,error));
    CHECK(f.Confirm(c,10999).kind == Kind::OpenCatalogue);
    CHECK(f.Update(c,18999).kind == Kind::Cancelled);
}
void RequiresFreshConfirmationPress() {
    VoiceConfirmationLatch latch;
    latch.Observe(true, true); // Held before the request, including auto-repeat.
    CHECK(!latch.Press(true));
    latch.Observe(true, false);
    CHECK(latch.Press(true));
    CHECK(!latch.Press(true));
    latch.Observe(true, false);
    latch.Observe(false, true); // Losing focus/chat access disarms the key.
    CHECK(!latch.Press(true));
}
void VoiceBindingsCannotBypassWantedConfirmation() {
    using keybinder::Action;
    using keybinder::ActionType;
    CHECK(keybinder::AreVoiceActionsAllowed({Action(ActionType::Command, "/stats")}));
    CHECK(keybinder::AreVoiceActionsAllowed({Action(ActionType::Chat, "Bin unterwegs."), Action(ActionType::Delay, "1000"), Action(ActionType::Command, "/r Bin unterwegs")}));
    CHECK(!keybinder::AreVoiceActionsAllowed({Action(ActionType::Command, "/speed 7")}));
    CHECK(!keybinder::AreVoiceActionsAllowed({Action(ActionType::Command, "SpEeD 7")}));
    CHECK(!keybinder::AreVoiceActionsAllowed({Action(ActionType::Command, "/su")}));
    CHECK(!keybinder::AreVoiceActionsAllowed({Action(ActionType::Command, "{input}")}));
    CHECK(!keybinder::AreVoiceActionsAllowed({Action(ActionType::Chat, "{input}")}));
    CHECK(!keybinder::AreVoiceActionsAllowed({Action(ActionType::Chat, " /speed 7")}));
    CHECK(!keybinder::AreVoiceActionsAllowed({Action(ActionType::Command, "/r hallo\n/speed 7")}));
    CHECK(!keybinder::AreVoiceActionsAllowed({Action(ActionType::KeyPress, "84")}));
    CHECK(!keybinder::AreVoiceActionsAllowed({Action(ActionType::Command, "/stats"), Action(ActionType::KeyPress, "84")}));
    CHECK(!keybinder::AreVoiceActionsAllowed({Action(ActionType::Command, "/unknown")}));
    CHECK(!keybinder::AreVoiceActionsAllowed({Action(ActionType::Delay, "60001")}));
    CHECK(!keybinder::AreVoiceActionsAllowed({}));
    CHECK(!keybinder::AreVoiceActionsAllowed({Action(ActionType::Chat, std::string("hello\0/speed", 12))}));
    CHECK(!keybinder::AreVoiceActionsAllowed({Action(ActionType::Command, "/r /speed 7")}));
}
} // namespace

int RunVoiceDispatchFlowTests() {
    checks = failures = 0;
    ConfirmedValidRequestOnlyOnce(); RejectUnsafeAndAmbiguousRequests();
    RejectChangedSessionPlayersOrDialogs(); TimeoutAndWrap(); RequiresFreshConfirmationPress();
    VoiceBindingsCannotBypassWantedConfirmation();
    std::printf("VoiceDispatchFlowTests: %d checks, %d failures\n", checks, failures);
    return failures;
}
#ifdef VOICE_DISPATCH_TEST_MAIN
int main() { return RunVoiceDispatchFlowTests(); }
#endif
