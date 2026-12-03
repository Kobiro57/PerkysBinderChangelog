#pragma once

#include <windows.h>
#include <cwctype>
#include <string_view>

namespace keybinder {

// A malformed or equally plausible different alternative must not execute a
// command. No-alternatives / unsupported-engine handling stays with SAPI.
inline bool VoiceAlternativeConflicts(std::wstring_view recognized, int confidence,
    std::wstring_view alternative, int alternativeConfidence, bool valid = true) {
    auto trim = [](std::wstring_view text) {
        while (!text.empty() && std::iswspace(text.front())) text.remove_prefix(1);
        while (!text.empty() && std::iswspace(text.back())) text.remove_suffix(1);
        return text;
    };
    recognized = trim(recognized);
    alternative = trim(alternative);
    if (!valid || recognized.empty() || alternative.empty() || confidence < -1 || confidence > 1
        || alternativeConfidence < -1 || alternativeConfidence > 1) return true;
    if (alternativeConfidence < confidence) return false;
    return CompareStringOrdinal(recognized.data(), static_cast<int>(recognized.size()),
        alternative.data(), static_cast<int>(alternative.size()), TRUE) != CSTR_EQUAL;
}
} // namespace keybinder
