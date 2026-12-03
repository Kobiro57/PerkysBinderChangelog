#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace keybinder {

// Dialog strings are normalized UTF-8. The bridge owns network/native UI I/O.
struct SpeedTicketDialog {
    int id = -1;
    int style = -1;
    std::string caption;
    std::string text;
};

struct SpeedTicketAction {
    enum class Kind { None, SelectRow, SubmitInput, Cancelled };
    Kind kind = Kind::None;
    int dialogId = -1;
    int row = -1;
    std::string input;
    std::string notice;
};

// Selects the exact 20 km/h / 8-point entry in the flat /su catalogue and
// submits the requested player ID once when the final input prompt matches.
class SpeedTicketFlow {
public:
    enum class Stage { Idle, Offence, PlayerInput };
    static constexpr unsigned long kStageTimeoutMs = 8000;

    static bool ParsePlayerId(const std::string& arguments, int& id);
    static bool ResolvePlayerTarget(const std::string& arguments,
        const std::vector<std::pair<int, std::string>>& players, int& id, std::string& error);
    bool Start(const std::string& arguments, unsigned long now, std::string& error);
    SpeedTicketAction OnDialog(const SpeedTicketDialog& dialog, unsigned long now);
    SpeedTicketAction Update(unsigned long now, bool connected = true);
    SpeedTicketAction Cancel(const std::string& reason);
    void Reset();

    bool IsActive() const { return stage_ != Stage::Idle; }
    Stage GetStage() const { return stage_; }
    int TargetPlayerId() const { return playerId_; }

private:
    Stage stage_ = Stage::Idle;
    int playerId_ = -1;
    unsigned long stageStartedAt_ = 0;
    std::optional<SpeedTicketDialog> lastHandledDialog_;
};

} // namespace keybinder
