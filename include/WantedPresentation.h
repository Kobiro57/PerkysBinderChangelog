#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace keybinder {
// 20-29 points retain green; orange begins at 30, red at 40.
inline std::uint32_t WantedPointsRgb(int points) {
    if (points >= 40) return 0x00FF3030u;
    if (points >= 30) return 0x00FFAA33u;
    return 0x0066DD66u;
}

inline std::string WantedNumber(const std::optional<int>& number) {
    return number && *number >= 0 ? std::to_string(*number) : "-";
}

inline std::string BuildWantedOverlayLine(const std::string& name, const std::optional<int>& playerId,
    const std::optional<int>& level, int points, const std::optional<int>& crimes) {
    const std::string id = playerId && *playerId >= 0 && *playerId < 1004 ? std::to_string(*playerId) : "?";
    return name + " (" + id + ") - WP-Level: " + WantedNumber(level)
        + " - WPS: " + std::to_string(points) + " - Taten: " + WantedNumber(crimes);
}
} // namespace keybinder
