#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace keybinder {

struct VoiceDevice {
    std::string id;
    std::string name;
};

enum class VoiceSignal { Begin, End, Confirm, Error };

// Returns a hint only for a recognized SAPI interference event; nullptr means
// that SAPI has not reported a condition for which we can offer a hint.
const char* VoiceInterferenceMessage(unsigned long code);

struct VoiceEvent {
    enum class Type { Listening, Level, Interference, PhraseReady, Recognized, NotRecognized, Error, Devices };
    Type type = Type::Error;
    std::uint64_t generation = 0;
    std::string text;
    int confidence = -1; // SAPI: -1 low, 0 normal, 1 high; -2 means unavailable.
    bool alternativesReported = false; // false can also mean the engine supplied no alternatives
    bool ambiguous = false;
    float level = 0.0f; // actual SAPI audio level, normalized to 0..1
    std::vector<VoiceDevice> microphones;
    std::vector<VoiceDevice> voices;
};

// Every operation is nonblocking on the caller. COM, audio and speech run only
// on the worker. No audio is saved. The caller must discard old generations.
class VoiceEngine {
public:
    VoiceEngine();
    ~VoiceEngine();
    VoiceEngine(const VoiceEngine&) = delete;
    VoiceEngine& operator=(const VoiceEngine&) = delete;

    std::uint64_t StartListening(const std::vector<std::string>& phrases,
                                 const std::string& microphoneId = {},
                                 const std::vector<std::string>& dispatchTargets = {},
                                 const std::vector<std::string>& dispatchOffences = {});
    void StopListening(); // close the microphone and emit at most one result
    void CancelListening(); // close the microphone and discard any result
    void Speak(const std::string& text, int volume = 100, const std::string& voiceId = {}, bool radioFilter = false);
    void PlaySignal(VoiceSignal signal, int volume = 100);
    void RefreshDevices();
    bool PollEvent(VoiceEvent& event);
    void Shutdown();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
