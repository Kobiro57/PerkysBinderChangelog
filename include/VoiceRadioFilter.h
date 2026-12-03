#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>

namespace keybinder {

// Transforms mono signed 16-bit PCM in memory. Invalid formats are rejected
// before changing the buffer. This function never records or writes a file.
bool ApplyVoiceRadioFilter(std::vector<std::int16_t>& samples, unsigned sampleRate);

// Owns a dedicated audio-output thread. The speech worker must serialize Play
// and StopAndWait: after PTT starts, no caller may queue another output until
// that speech session ends. Never call StopAndWait from the game thread.
class VoiceRadioPlayback {
public:
    VoiceRadioPlayback();
    ~VoiceRadioPlayback();
    VoiceRadioPlayback(const VoiceRadioPlayback&) = delete;
    VoiceRadioPlayback& operator=(const VoiceRadioPlayback&) = delete;

    // Queues one already-filtered mono 16-bit PCM buffer. Replaces old audio.
    // False means invalid input, shutdown, or a previous audio-device fault.
    bool Play(std::vector<std::int16_t> samples, unsigned sampleRate);
    // Immediately invalidates queued/current playback without waiting.
    void Stop();
    // True means the queued audio is discarded and the output device released.
    // If false, capture must stay closed; a timeout is never proof of silence.
    bool StopAndWait(std::chrono::milliseconds timeout);
    // Reports and clears an asynchronous output-device/playback error.
    bool TakeError();
    void Shutdown();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
