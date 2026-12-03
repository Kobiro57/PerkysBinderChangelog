#include "../include/VoiceDispatchFlow.h"

#include <windows.h>
#include <algorithm>
#include <charconv>
#include <cctype>
#include <sstream>
#include <string_view>

namespace keybinder {
namespace {
std::string Plain(const std::string& value) {
    if (value.size() > 32768 || value.find('\0') != std::string::npos) return {};
    std::string out;
    for (std::size_t i = 0; i < value.size();) {
        if (value[i] == '{') {
            const auto end = value.find('}', i + 1);
            if (end != std::string::npos && (end - i == 7 || end - i == 9)
                && std::all_of(value.begin() + i + 1, value.begin() + end,
                    [](unsigned char ch) { return std::isxdigit(ch) != 0; })) {
                i = end + 1; continue;
            }
        }
        out.push_back(value[i++]);
    }
    const auto first = out.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return out.substr(first, out.find_last_not_of(" \t\r\n") - first + 1);
}
std::wstring Wide(const std::string& input) {
    if (input.empty() || input.size() > 32768) return {};
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, input.data(), static_cast<int>(input.size()), nullptr, 0);
    if (!size) return {};
    std::wstring out(size, L'\0');
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, input.data(), static_cast<int>(input.size()), out.data(), size)) return {};
    return out;
}
bool Equals(const std::string& left, const std::string& right) {
    const auto a = Wide(Plain(left)), b = Wide(Plain(right));
    return !a.empty() && !b.empty() && CompareStringOrdinal(a.data(), static_cast<int>(a.size()),
        b.data(), static_cast<int>(b.size()), TRUE) == CSTR_EQUAL;
}
std::vector<std::string> Rows(const std::string& text) {
    std::vector<std::string> result;
    if (text.size() > 32768 || text.find('\0') != std::string::npos) return result;
    std::istringstream input(text);
    std::string row;
    while (std::getline(input, row)) result.push_back(Plain(row));
    return result;
}
bool ValidSimple(const std::string& value, std::size_t limit) {
    return !value.empty() && value.size() <= limit && value.find_first_of("\r\n\t") == std::string::npos
        && value.find('\0') == std::string::npos && !Wide(value).empty();
}
bool Number(const std::string& text, int& number) {
    const std::string plain = Plain(text);
    if (plain.empty()) return false;
    int value = -1;
    auto parsed = std::from_chars(plain.data(), plain.data() + plain.size(), value);
    if (parsed.ec != std::errc{} || parsed.ptr != plain.data() + plain.size() || value < 0 || value > 10000) return false;
    number = value; return true;
}
bool SameDialog(const VoiceDispatchDialog& a, const VoiceDispatchDialog& b) {
    return a.id == b.id && a.style == b.style && a.caption == b.caption && a.text == b.text;
}
bool CurrentPlayer(const VoiceDispatchContext& context, int id, const std::string& name) {
    int count = 0;
    bool matches = false;
    for (const auto& player : context.players) {
        if (player.first != id) continue;
        ++count;
        matches = Equals(player.second, name);
    }
    return count == 1 && matches;
}
} // namespace

bool VoiceDispatchFlow::Prepare(const VoiceDispatchContext& context, const std::string& recognized,
    const std::string& player, const std::string& offence, bool confident, std::uint32_t now,
    std::uint32_t confirmationMs, std::string& error) {
    error.clear();
    if (IsActive()) { error = "Es wartet bereits eine Anfrage."; return false; }
    if (!context.connected || !context.police || !context.foreground || context.session.empty()) { error = "Polizeizugeh\xC3\xB6rigkeit oder Spielstatus nicht best\xC3\xA4tigt."; return false; }
    if (!confident || !ValidSimple(Plain(player), 24) || !ValidSimple(Plain(offence), 200)
        || !ValidSimple(Plain(recognized), 512)) { error = "Sprachbefehl konnte nicht eindeutig erkannt werden."; return false; }
    const auto wanted = Plain(player);
    int numeric = -1;
    const bool isNumber = Number(wanted, numeric);
    int id = -1;
    std::string name;
    for (const auto& item : context.players) {
        if (item.first < 0 || item.first > 1003 || !ValidSimple(item.second, 24)) continue;
        if ((isNumber && item.first == numeric) || (!isNumber && Equals(item.second, wanted))) {
            if (id != -1) { error = "Spieler konnte nicht eindeutig erkannt werden."; return false; }
            id = item.first; name = item.second;
        }
    }
    if (id == -1) { error = "Spieler konnte nicht eindeutig erkannt werden."; return false; }
    stage_ = Stage::AwaitConfirmation;
    session_ = context.session; recognized_ = Plain(recognized);
    playerName_ = name; playerId_ = id; offence_ = Plain(offence); points_ = -1;
    stageAt_ = now;
    confirmationMs_ = (std::max)(std::uint32_t{1000}, (std::min)(confirmationMs, std::uint32_t{60000}));
    hasLastDialog_ = false;
    return true;
}

VoiceDispatchAction VoiceDispatchFlow::Update(const VoiceDispatchContext& context, std::uint32_t now) {
    if (!IsActive()) return {};
    if (!context.connected || !context.police || !context.foreground || context.session.empty() || context.session != session_
        || !CurrentPlayer(context, playerId_, playerName_)) return Cancel("Wanted-Vergabe abgebrochen.");
    const auto timeout = stage_ == Stage::AwaitConfirmation ? confirmationMs_ : kDialogTimeoutMs;
    if (static_cast<std::uint32_t>(now - stageAt_) >= timeout)
        return Cancel(stage_ == Stage::AwaitConfirmation ? "Best\xC3\xA4tigungszeit abgelaufen." : "Wanted-Dialog hat nicht rechtzeitig geantwortet.");
    return {};
}

VoiceDispatchAction VoiceDispatchFlow::Confirm(const VoiceDispatchContext& context, std::uint32_t now) {
    if (auto action = Update(context, now); action.kind != VoiceDispatchAction::Kind::None) return action;
    if (stage_ != Stage::AwaitConfirmation || context.inputBlocked) return {};
    stage_ = Stage::AwaitCatalogue; stageAt_ = now;
    VoiceDispatchAction result; result.kind = VoiceDispatchAction::Kind::OpenCatalogue; return result;
}

VoiceDispatchAction VoiceDispatchFlow::OnDialog(const VoiceDispatchContext& context, const VoiceDispatchDialog& dialog, std::uint32_t now) {
    if (auto action = Update(context, now); action.kind != VoiceDispatchAction::Kind::None) return action;
    if (stage_ == Stage::Idle || stage_ == Stage::AwaitConfirmation) return {};
    if (hasLastDialog_ && SameDialog(lastDialog_, dialog)) return {};
    if (dialog.id < 0 || dialog.id > 32767) return Cancel("Wanted-Dialog geschlossen.");
    VoiceDispatchAction action; action.dialogId = dialog.id;
    if (stage_ == Stage::AwaitCatalogue && (dialog.style == 4 || dialog.style == 5)
        && Equals(dialog.caption, "Staat \xC2\xBB Wantedkatalog")) {
        const auto rows = Rows(dialog.text);
        const std::size_t start = dialog.style == 5 ? 1 : 0;
        if (rows.size() <= start) return Cancel("Wantedkatalog ist unvollst\xC3\xA4ndig.");
        if (start && !Equals(rows[0], "Tatbestand\tWantedpunkte")) return Cancel("Wantedkatalog wurde nicht erkannt.");
        int selected = -1, points = -1;
        std::string label;
        for (std::size_t i = start; i < rows.size(); ++i) {
            const auto tab = rows[i].find('\t');
            if (tab == std::string::npos || !Equals(rows[i].substr(0, tab), offence_)) continue;
            int current = -1;
            if (selected >= 0 || !Number(rows[i].substr(tab + 1), current)) return Cancel("Tatbestand ist nicht eindeutig.");
            selected = static_cast<int>(i - start); points = current; label = Plain(rows[i].substr(0, tab));
        }
        if (selected < 0) return Cancel("Tatbestand wurde im Serverkatalog nicht gefunden.");
        points_ = points; offence_ = label; stage_ = Stage::AwaitPlayerInput; stageAt_ = now;
        lastDialog_ = dialog; hasLastDialog_ = true;
        action.kind = VoiceDispatchAction::Kind::SelectOffence; action.row = selected; action.input = label;
        return action;
    }
    if (stage_ == Stage::AwaitPlayerInput && dialog.style == 1 && Equals(dialog.caption, "Wanteds vergeben")) {
        bool reason = false, points = false, prompt = false;
        for (const auto& row : Rows(dialog.text)) {
            const auto colon = row.find(':');
            if (colon == std::string::npos) continue;
            if (Equals(row.substr(0, colon), "Grund")) {
                if (reason || !Equals(row.substr(colon + 1), offence_)) return Cancel("Tatbestand im Eingabedialog stimmt nicht \xC3\xBC" "berein.");
                reason = true;
            } else if (Equals(row.substr(0, colon), "Wantedpunkte")) {
                int value = -1;
                if (points || !Number(row.substr(colon + 1), value) || value != points_) return Cancel("Wantedpunkte im Eingabedialog stimmen nicht \xC3\xBC" "berein.");
                points = true;
            } else if (Equals(row.substr(0, colon), "Bitte Spieler-ID oder Name eingeben")) prompt = true;
        }
        if (!reason || !points || !prompt) return Cancel("Wanted-Eingabedialog wurde nicht erkannt.");
        action.kind = VoiceDispatchAction::Kind::SubmitPlayer; action.row = -1; action.input = std::to_string(playerId_);
        Reset(); return action;
    }
    return Cancel("Unerwarteter Wanted-Dialog.");
}

VoiceDispatchAction VoiceDispatchFlow::Cancel(const std::string& reason) {
    if (!IsActive()) return {};
    Reset(); VoiceDispatchAction action; action.kind = VoiceDispatchAction::Kind::Cancelled; action.notice = reason; return action;
}
void VoiceDispatchFlow::Reset() {
    stage_ = Stage::Idle; session_.clear(); recognized_.clear(); playerName_.clear(); offence_.clear();
    playerId_ = points_ = -1; stageAt_ = 0; confirmationMs_ = 10000; hasLastDialog_ = false; lastDialog_ = {};
}
std::uint32_t VoiceDispatchFlow::RemainingMs(std::uint32_t now) const {
    if (stage_ != Stage::AwaitConfirmation) return 0;
    const auto elapsed = static_cast<std::uint32_t>(now - stageAt_);
    return elapsed >= confirmationMs_ ? 0 : confirmationMs_ - elapsed;
}
} // namespace keybinder
