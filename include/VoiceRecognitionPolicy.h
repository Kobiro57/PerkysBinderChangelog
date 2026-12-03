#pragma once

#include <windows.h>
#include <cwctype>
#include <cmath>
#include <string_view>

namespace keybinder {

inline std::wstring_view VoiceTrimPhrase(std::wstring_view text) {
    while (!text.empty() && std::iswspace(text.front())) text.remove_prefix(1);
    while (!text.empty() && std::iswspace(text.back())) text.remove_suffix(1);
    return text;
}

inline bool VoiceSamePhrase(std::wstring_view recognized, std::wstring_view alternative) {
    recognized = VoiceTrimPhrase(recognized);
    alternative = VoiceTrimPhrase(alternative);
    return !recognized.empty() && !alternative.empty() && CompareStringOrdinal(recognized.data(),
        static_cast<int>(recognized.size()), alternative.data(), static_cast<int>(alternative.size()), TRUE) == CSTR_EQUAL;
}

// SAPI confidence is only low/normal/high: equality of that category does not
// mean equal probability. Alternatives are ordered by the recognizer. An
// engine-specific score can report equal values when both scores exist;
// -1 denotes an unavailable score. Equal or higher reported values are
// conservatively rejected; missing data is not treated as an observed tie.
inline bool VoiceAlternativeConflicts(std::wstring_view recognized, int confidence,
    std::wstring_view alternative, int alternativeConfidence, bool valid = true,
    float engineConfidence = -1.0f, float alternativeEngineConfidence = -1.0f) {
    recognized = VoiceTrimPhrase(recognized);
    alternative = VoiceTrimPhrase(alternative);
    if (!valid || recognized.empty() || alternative.empty() || confidence < -1 || confidence > 1
        || alternativeConfidence < -1 || alternativeConfidence > 1) return true;
    if (VoiceSamePhrase(recognized, alternative)) return false;
    if (alternativeConfidence > confidence) return true;
    if (alternativeConfidence < confidence) return false;
    const bool scoresAvailable = std::isfinite(engineConfidence) && std::isfinite(alternativeEngineConfidence)
        && engineConfidence >= 0.0f && alternativeEngineConfidence >= 0.0f;
    return scoresAvailable && alternativeEngineConfidence >= engineConfidence;
}
} // namespace keybinder
