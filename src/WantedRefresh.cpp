#include "../include/WantedRefresh.h"
#include "../include/WantedListTracker.h"
#include <cctype>

namespace keybinder {

void WantedRefresh::Reset() {
    session_.clear();
    requestedAt_ = 0;
    hasRequested_ = pending_ = headerSeen_ = false;
    retryDelayMs_ = kIntervalMs;
}

void WantedRefresh::CancelRequest() { pending_ = headerSeen_ = false; }

void WantedRefresh::Expire(unsigned long now) {
    if (pending_ && static_cast<unsigned long>(now - requestedAt_) >= kResponseTimeoutMs) {
        if (!headerSeen_) retryDelayMs_ = kFailureRetryMs;
        CancelRequest();
    }
}

bool WantedRefresh::Update(const WantedRefreshContext& context, unsigned long now) {
    if (!context.connected || context.session.empty()) { Reset(); return false; }
    if (session_ != context.session) { Reset(); session_ = context.session; }
    Expire(now);
    if (!context.enabled || !context.policeAllowed || !context.localActive) {
        CancelRequest();
        if (!context.enabled) retryDelayMs_ = kIntervalMs;
        return false;
    }
    if (pending_ || context.busy || !context.detailsNeeded
        || (hasRequested_ && static_cast<unsigned long>(now - requestedAt_) < retryDelayMs_)) return false;
    requestedAt_ = now;
    hasRequested_ = pending_ = true;
    headerSeen_ = false;
    return true;
}

bool WantedRefresh::ShouldDisplay(const std::string& line, bool trustedServer, unsigned long now) {
    Expire(now);
    if (!trustedServer || !pending_) return true;
    if (WantedListTracker::IsListHeader(line)) {
        headerSeen_ = true;
        retryDelayMs_ = kIntervalMs;
        return false;
    }
    if (WantedListTracker::IsEmptyListLine(line)) {
        retryDelayMs_ = kIntervalMs;
        CancelRequest();
        return false;
    }
    return !headerSeen_ || !WantedListTracker::ParseWantedRow(line).has_value();
}

void WantedRefresh::ObserveManualCommand(const std::string& command, unsigned long now) {
    const auto first = command.find_first_not_of(" \t\r\n");
    if (first == std::string::npos || command[first] != '/') return;
    auto end = command.find_first_of(" \t\r\n", first);
    if (end == std::string::npos) end = command.size();
    std::string name = command.substr(first + 1, end - first - 1);
    for (char& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (name != "wanteds") return;
    CancelRequest();
    // A manual refresh gets the same cooldown, preventing an automatic request
    // immediately after the player's visible list.
    requestedAt_ = now;
    hasRequested_ = true;
    retryDelayMs_ = kIntervalMs;
}

} // namespace keybinder
