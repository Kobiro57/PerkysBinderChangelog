#include "../include/VoiceRadioFilter.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

int RunVoiceRadioFilterTests() {
    int checks = 0, failures = 0;
    auto check = [&](bool ok, const char* message) {
        ++checks;
        if (!ok) { ++failures; std::printf("[FAIL] VoiceRadioFilter: %s\n", message); }
    };

    std::vector<std::int16_t> silence(1600, 0);
    check(keybinder::ApplyVoiceRadioFilter(silence, 16000), "valid mono PCM");
    check(std::all_of(silence.begin(), silence.end(), [](auto value) { return value == 0; }), "silence remains silent");

    std::vector<std::int16_t> dc(16000, 12000);
    check(keybinder::ApplyVoiceRadioFilter(dc, 16000), "DC signal accepted");
    check(std::abs(static_cast<int>(dc.back())) < std::abs(static_cast<int>(dc[0])), "low frequencies attenuated");

    std::vector<std::int16_t> input = {-32768, 32767, -32000, 30000, 0, 0, 12000};
    auto copy = input;
    check(keybinder::ApplyVoiceRadioFilter(input, 22050), "extreme PCM accepted");
    check(keybinder::ApplyVoiceRadioFilter(copy, 22050) && copy == input, "deterministic output");
    check(input.size() == 7, "sample count unchanged");

    std::vector<std::int16_t> invalid = {123, -456};
    const auto original = invalid;
    check(!keybinder::ApplyVoiceRadioFilter(invalid, 7999) && invalid == original, "invalid rate rejected unchanged");
    check(!keybinder::ApplyVoiceRadioFilter(invalid, 96001) && invalid == original, "excessive rate rejected unchanged");
    std::vector<std::int16_t> empty;
    check(!keybinder::ApplyVoiceRadioFilter(empty, 16000), "empty buffer rejected");
    std::vector<std::int16_t> tooLong(8000 * 30 + 1, 7);
    check(!keybinder::ApplyVoiceRadioFilter(tooLong, 8000) && tooLong.front() == 7 && tooLong.back() == 7,
          "oversize buffer rejected unchanged");

    std::printf("VoiceRadioFilterTests: %d checks, %d failures\n", checks, failures);
    return failures;
}
