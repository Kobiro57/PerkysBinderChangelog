#include "../include/VoiceEngine.h"
#include "../include/VoiceRecognitionPolicy.h"
#include <chrono>
#include <cstdio>
#include <thread>
#include <sapi.h>
#include <cstring>

int RunVoiceEngineTests() {
    int checks = 0, failures = 0;
    auto check = [&](bool ok, const char* text) {
        ++checks;
        if (!ok) { ++failures; std::printf("[FAIL] VoiceEngine: %s\n", text); }
    };
    using keybinder::VoiceAlternativeConflicts;
    check(!VoiceAlternativeConflicts(L" Statistik ", 0, L"STATISTIK", 0), "same phrase ignores case and outer spaces");
    check(!VoiceAlternativeConflicts(L"Statistik", 0, L"Inventar", 0), "coarse category equality without engine scores is not a measured tie");
    check(VoiceAlternativeConflicts(L"Statistik", 0, L"Inventar", 0, true, 0.6f, 0.6f), "different phrases with equal real scores rejected");
    check(VoiceAlternativeConflicts(L"Statistik", 0, L"Inventar", 0, true, 0.5f, 0.7f), "alternative with higher real score rejected");
    check(!VoiceAlternativeConflicts(L"Statistik", 0, L"Inventar", 0, true, 0.7f, 0.5f), "ranked alternative with lower real score accepted");
    check(VoiceAlternativeConflicts(L"Statistik", 0, L"Inventar", 1), "more confident different phrase rejected");
    check(!VoiceAlternativeConflicts(L"Statistik", 1, L"Inventar", 0), "lower confidence alternative does not override");
    check(VoiceAlternativeConflicts(L"Statistik", 0, L"", -1), "empty malformed alternative rejected");
    check(VoiceAlternativeConflicts(L"Statistik", 0, L" \t ", 0), "whitespace-only alternative rejected");
    check(VoiceAlternativeConflicts(L"Statistik", 0, L"Inventar", 0, false), "unreadable alternative rejected");
    check(VoiceAlternativeConflicts(L"Statistik", 2, L"Statistik", 0), "unknown confidence rejected");
    check(keybinder::VoiceSamePhrase(L" Statistik ", L"STATISTIK"), "repeated same phrase does not conflict");
    check(!keybinder::VoiceSamePhrase(L"Statistik", L"Inventar"), "distinct consecutive phrases conflict");
    check(keybinder::VoiceInterferenceMessage(SPINTERFERENCE_TOOQUIET) != nullptr, "quiet signal gives a hint");
    check(keybinder::VoiceInterferenceMessage(SPINTERFERENCE_TOOLOUD) != nullptr, "loud signal gives a hint");
    check(keybinder::VoiceInterferenceMessage(SPINTERFERENCE_NOSIGNAL) != nullptr, "missing signal gives a hint");
    check(keybinder::VoiceInterferenceMessage(SPINTERFERENCE_NONE) == nullptr, "no interference gives no hint");
    check(keybinder::VoiceInterferenceMessage(9999) == nullptr, "unknown interference gives no invented hint");
    keybinder::VoiceEngine engine;
    keybinder::VoiceEvent event;
    check(!engine.PollEvent(event), "no events before a request");
    engine.RefreshDevices(); // Enumeration does not open or record a microphone.
    bool received = false;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < deadline) {
        while (engine.PollEvent(event)) {
            if (event.type == keybinder::VoiceEvent::Type::Devices) {
                received = true;
                for (const auto& device : event.microphones) check(!device.id.empty(), "microphone token id");
                for (const auto& voice : event.voices) check(!voice.id.empty(), "voice token id");
            }
        }
        if (received) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    check(received, "asynchronous device enumeration returned");
    // Empty grammar cannot reach SetInput, so these checks do not capture audio.
    const auto generation = engine.StartListening({});
    bool ended = false;
    const auto errorDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < errorDeadline && !ended) {
        while (engine.PollEvent(event)) {
            if (event.generation == generation && event.type == keybinder::VoiceEvent::Type::Error) ended = true;
            check(event.type != keybinder::VoiceEvent::Type::Listening, "empty grammar never opens recording");
        }
        if (!ended) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    check(ended, "empty grammar or missing engine produces an error");
    engine.CancelListening();
    const auto quick = engine.StartListening({});
    engine.StopListening();
    ended = false;
    const auto quickDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < quickDeadline && !ended) {
        while (engine.PollEvent(event)) {
            if (event.generation == quick && (event.type == keybinder::VoiceEvent::Type::NotRecognized
                || event.type == keybinder::VoiceEvent::Type::Error)) ended = true;
            check(event.type != keybinder::VoiceEvent::Type::Listening, "quick stop never opens recording for empty grammar");
        }
        if (!ended) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    check(ended, "quick release terminates recognition");
    engine.Shutdown();
    engine.Shutdown(); // Explicit shutdown plus destructor must be safe.
    std::printf("VoiceEngineTests: %d checks, %d failures\n", checks, failures);
    return failures;
}

#ifdef VOICE_ENGINE_TEST_MAIN
int main() { return RunVoiceEngineTests(); }
#endif
