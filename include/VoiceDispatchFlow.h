#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace keybinder {

struct VoiceDispatchContext {
    std::string session;
    bool connected = false;
    bool police = false;
    bool foreground = true;
    bool inputBlocked = false;
    std::vector<std::pair<int, std::string>> players;
};

struct VoiceDispatchDialog {
    int id = -1;
    int style = -1;
    std::string caption;
    std::string text;
};

struct VoiceDispatchAction {
    enum class Kind { None, OpenCatalogue, SelectOffence, SubmitPlayer, Cancelled };
    Kind kind = Kind::None;
    int dialogId = -1;
    int row = -1;
    std::string input;
    std::string notice;
};

// Pure game-thread state machine. It never sends commands or dialog responses.
// Callers must dispatch returned actions only after confirming current context.
class VoiceDispatchFlow {
public:
    enum class Stage { Idle, AwaitConfirmation, AwaitCatalogue, AwaitPlayerInput };
    static constexpr std::uint32_t kDialogTimeoutMs = 8000;
    bool Prepare(const VoiceDispatchContext& context, const std::string& recognized,
                 const std::string& player, const std::string& offence, bool confident,
                 std::uint32_t now, std::uint32_t confirmationMs, std::string& error);
    VoiceDispatchAction Confirm(const VoiceDispatchContext& context, std::uint32_t now);
    VoiceDispatchAction OnDialog(const VoiceDispatchContext& context, const VoiceDispatchDialog& dialog, std::uint32_t now);
    VoiceDispatchAction Update(const VoiceDispatchContext& context, std::uint32_t now);
    VoiceDispatchAction Cancel(const std::string& reason);
    void Reset();
    Stage GetStage() const { return stage_; }
    bool IsActive() const { return stage_ != Stage::Idle; }
    const std::string& Recognized() const { return recognized_; }
    const std::string& PlayerName() const { return playerName_; }
    const std::string& Offence() const { return offence_; }
    int PlayerId() const { return playerId_; }
    int Points() const { return points_; }
    std::uint32_t RemainingMs(std::uint32_t now) const;
private:
    Stage stage_ = Stage::Idle;
    std::string session_, recognized_, playerName_, offence_;
    int playerId_ = -1, points_ = -1;
    std::uint32_t stageAt_ = 0, confirmationMs_ = 10000;
    VoiceDispatchDialog lastDialog_;
    bool hasLastDialog_ = false;
};

} // namespace keybinder
