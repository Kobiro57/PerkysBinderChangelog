#pragma once

#include <cstdint>
#include <mutex>
#include <string>

namespace keybinder {

// Only call Observe for a normalized, trusted server INFO line. The chat hook
// may run outside the game thread, so it only queues the request; the actual
// command must be sent from the update thread.
class DailyCaseTracker {
public:
    static constexpr std::uint64_t kPendingLifetimeMs = 60000;
    static constexpr std::uint64_t kDuplicateWindowMs = 60000;
    static constexpr std::uint64_t kRetryIntervalMs = 1000;

    void Observe(const std::string& session, const std::string& line, std::uint64_t now) {
        if (session.empty() || line != "INFO: Dein t\xC3\xA4gliches Case wartet auf dich! Hole es dir mit /dailycase ab.") return;
        std::lock_guard<std::mutex> lock(mutex_);
        if (session == sentSession_ && now >= sentAt_ && now - sentAt_ < kDuplicateWindowMs) return;
        if (pending_ && session == pendingSession_) return;
        pending_ = true;
        pendingSession_ = session;
        pendingAt_ = now;
        nextAttemptAt_ = now;
    }

    bool BeginAttempt(const std::string& session, bool enabled, bool ready, std::uint64_t now) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!pending_) return false;
        if (!enabled || session.empty() || session != pendingSession_ || now < pendingAt_ ||
            now - pendingAt_ > kPendingLifetimeMs) {
            pending_ = false;
            pendingSession_.clear();
            return false;
        }
        if (!ready || now < nextAttemptAt_) return false;
        nextAttemptAt_ = now + kRetryIntervalMs;
        return true;
    }

    void FinishAttempt(const std::string& session, bool sent, std::uint64_t now) {
        if (!sent) return;
        std::lock_guard<std::mutex> lock(mutex_);
        if (!pending_ || session != pendingSession_) return;
        pending_ = false;
        pendingSession_.clear();
        sentSession_ = session;
        sentAt_ = now;
    }

private:
    std::mutex mutex_;
    bool pending_ = false;
    std::string pendingSession_, sentSession_;
    std::uint64_t pendingAt_ = 0, nextAttemptAt_ = 0, sentAt_ = 0;
};
} // namespace keybinder
