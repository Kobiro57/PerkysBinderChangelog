#pragma once

#include <string>

namespace keybinder {

struct WantedRefreshContext {
    std::string session;
    bool enabled = false;
    bool policeAllowed = false;
    bool connected = false;
    bool localActive = false;
    bool busy = false;
    bool detailsNeeded = false;
};

// Coordinates only the Binder's own bounded /wanteds requests. Parsing and
// freshness of the resulting data belong to WantedListTracker.
class WantedRefresh {
public:
    static constexpr unsigned long kIntervalMs = 15000;
    static constexpr unsigned long kResponseTimeoutMs = 3000;
    static constexpr unsigned long kFailureRetryMs = 120000;

    bool Update(const WantedRefreshContext& context, unsigned long now);
    bool ShouldDisplay(const std::string& line, bool trustedServer, unsigned long now);
    void ObserveManualCommand(const std::string& command, unsigned long now);
    void CancelRequest();
    void Reset();
    bool IsPending() const { return pending_; }

private:
    void Expire(unsigned long now);
    std::string session_;
    unsigned long requestedAt_ = 0;
    bool hasRequested_ = false;
    bool pending_ = false;
    bool headerSeen_ = false;
    unsigned long retryDelayMs_ = kIntervalMs;
};

} // namespace keybinder
