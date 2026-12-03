#include "../include/SAMPBridge.h"
#include "../include/FactionAccess.h"
#include <algorithm>
#include <cstring>
#include <regex>

namespace {
unsigned long VoiceTick() {
#ifdef KEYBINDER_TESTING
    const auto& hooks = SAMPBridge::GetTestingHooks();
    return hooks.getTickCount ? hooks.getTickCount() : GetTickCount();
#else
    return GetTickCount();
#endif
}
std::string VoiceGameText(const std::string& text) {
    if (text.empty() || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0) > 0) return text;
    const int size = MultiByteToWideChar(CP_ACP, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (!size) return {};
    std::wstring wide(size, L'\0');
    MultiByteToWideChar(CP_ACP, 0, text.data(), static_cast<int>(text.size()), wide.data(), size);
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(), size, nullptr, 0, nullptr, nullptr);
    std::string out(bytes, '\0');
    if (bytes) WideCharToMultiByte(CP_UTF8, 0, wide.data(), size, out.data(), bytes, nullptr, nullptr);
    return out;
}
std::string VoiceCaption(const std::string& text) {
    static const std::regex color(R"(\{[[:xdigit:]]{6}([[:xdigit:]]{2})?\})");
    return std::regex_replace(VoiceGameText(text), color, "");
}
} // namespace

keybinder::VoiceDispatchContext SAMPBridge::CaptureVoiceDispatchContext() const {
    keybinder::VoiceDispatchContext context;
    auto* network = GetNetGame();
    const auto* local = GetLocalPlayer();
    const auto ownName = GetLocalPlayerName();
    context.connected = initialized_ && network && network->m_nGameState == sampapi::v03dl::CNetGame::GAME_MODE_CONNECTED
        && local && local->m_bIsActive && !local->m_bIsWasted && !local->m_bDoesSpectating && !ownName.empty();
    if (!context.connected) return context;
    context.session = std::string(network->m_szHostAddress, strnlen(network->m_szHostAddress, 257))
        + ":" + std::to_string(network->m_nPort) + "/" + ownName;
    bool access = false;
    try { access = voiceDispatchAccessProvider_ && voiceDispatchAccessProvider_(); }
    catch (...) { access = false; }
    context.police = access && keybinder::IsPoliceMember(GetLocalFaction());
#ifndef KEYBINDER_TESTING
    DWORD foregroundProcess = 0;
    const HWND foreground = GetForegroundWindow();
    if (foreground) GetWindowThreadProcessId(foreground, &foregroundProcess);
    context.foreground = foregroundProcess == GetCurrentProcessId();
#endif
    context.inputBlocked = !GetInput() || manualInputOwner_ || IsChatOpen() || IsDialogOpen() || IsCursorActive();
    if (engineInputBlocked_) {
        try { context.inputBlocked = context.inputBlocked || engineInputBlocked_(); }
        catch (...) { context.inputBlocked = true; }
    }
#ifdef KEYBINDER_TESTING
    const auto& lookup = GetTestingHooks().getPlayerName;
    if (lookup) for (int id = 0; id < 1004; ++id) {
        const auto name = lookup(id);
        if (!name.empty()) context.players.emplace_back(id, VoiceGameText(name));
    }
#else
    auto* pool = network->GetPlayerPool();
    if (pool) for (int id = 0; id < 1004; ++id) {
        if (id != pool->m_nLocalPlayerId && !pool->IsConnected(id)) continue;
        const char* name = pool->GetName(id);
        if (name && *name) context.players.emplace_back(id, VoiceGameText(name));
    }
#endif
    return context;
}

std::vector<std::pair<int, std::string>> SAMPBridge::GetVoiceDispatchPlayers() const {
    auto context = CaptureVoiceDispatchContext();
    return context.police && context.connected ? std::move(context.players) : std::vector<std::pair<int, std::string>>{};
}

bool SAMPBridge::RequestVoiceDispatch(const std::string& recognized, const std::string& player,
    const std::string& offence, bool confident, unsigned long timeoutMs, std::string& error) {
    if (speedTicketFlow_.IsActive() || manualStateSyncPending_
        || (startupStatsRequested_ && !startupStatsComplete_ && !startupStatsFailed_)
        || (startupJobSkillsRequested_ && !startupJobSkillsComplete_ && !startupJobSkillsFailed_)) {
        error = "Ein anderer Dialogvorgang l\xC3\xA4uft bereits."; return false;
    }
    const auto context = CaptureVoiceDispatchContext();
    if (context.inputBlocked) { error = "Bitte zuerst Chat oder Dialog schlie\xC3\x9F" "en."; return false; }
    return voiceDispatchFlow_.Prepare(context, recognized, player, offence, confident,
        static_cast<std::uint32_t>(VoiceTick()), static_cast<std::uint32_t>(timeoutMs), error);
}

bool SAMPBridge::ConfirmVoiceDispatch() {
    if (speedTicketFlow_.IsActive() || manualStateSyncPending_
        || (startupStatsRequested_ && !startupStatsComplete_ && !startupStatsFailed_)
        || (startupJobSkillsRequested_ && !startupJobSkillsComplete_ && !startupJobSkillsFailed_)) {
        CancelVoiceDispatch();
        return false;
    }
    const auto action = voiceDispatchFlow_.Confirm(CaptureVoiceDispatchContext(), static_cast<std::uint32_t>(VoiceTick()));
    if (action.kind == keybinder::VoiceDispatchAction::Kind::Cancelled) {
        ClearVoiceDispatchDialogs();
        QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} " + action.notice); return false;
    }
    if (action.kind != keybinder::VoiceDispatchAction::Kind::OpenCatalogue) return false;
    ClearVoiceDispatchDialogs();
    const auto checked = voiceDispatchFlow_.Update(CaptureVoiceDispatchContext(), static_cast<std::uint32_t>(VoiceTick()));
    if (checked.kind == keybinder::VoiceDispatchAction::Kind::Cancelled) {
        QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} " + checked.notice);
        return false;
    }
    captureVoiceDispatchDialogs_.store(true, std::memory_order_release);
    if (SendCommand("/su")) return true;
    voiceDispatchFlow_.Cancel("Wantedkatalog konnte nicht ge\xC3\xB6" "ffnet werden.");
    ClearVoiceDispatchDialogs();
    QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Wantedkatalog konnte nicht ge\xC3\xB6" "ffnet werden."); return false;
}

void SAMPBridge::ClearVoiceDispatchDialogs() {
    captureVoiceDispatchDialogs_.store(false, std::memory_order_release);
    pendingVoiceDispatchDialogs_.clear();
    std::lock_guard<std::mutex> lock(startupStatsMutex_);
    voiceDispatchDialogs_.clear();
}

void SAMPBridge::CancelVoiceDispatch() {
    const auto action = voiceDispatchFlow_.Cancel("Wanted-Vergabe abgebrochen.");
    ClearVoiceDispatchDialogs();
    if (action.kind == keybinder::VoiceDispatchAction::Kind::Cancelled)
        QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} " + action.notice);
}

void SAMPBridge::UpdateVoiceDispatchFlow(unsigned long now) {
    if (!voiceDispatchFlow_.IsActive()) return;
    auto action = voiceDispatchFlow_.Update(CaptureVoiceDispatchContext(), static_cast<std::uint32_t>(now));
    if (action.kind == keybinder::VoiceDispatchAction::Kind::Cancelled) {
        ClearVoiceDispatchDialogs();
        QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} " + action.notice); return;
    }
    if (voiceDispatchFlow_.GetStage() == keybinder::VoiceDispatchFlow::Stage::AwaitConfirmation) return;
    std::vector<keybinder::StatsDialogEvent> received;
    {
        std::lock_guard<std::mutex> lock(startupStatsMutex_);
        received.swap(voiceDispatchDialogs_);
    }
    for (auto& event : received) if (pendingVoiceDispatchDialogs_.size() < 8) pendingVoiceDispatchDialogs_.push_back(std::move(event));
    while (voiceDispatchFlow_.IsActive() && !pendingVoiceDispatchDialogs_.empty()) {
        const auto* dialog = GetDialog();
        if (!dialog || !dialog->m_bIsActive) break;
        const auto event = pendingVoiceDispatchDialogs_.front();
        if (dialog->m_nId != event.id || dialog->m_nType != event.style) {
            pendingVoiceDispatchDialogs_.erase(pendingVoiceDispatchDialogs_.begin());
            continue;
        }
        // The native dialog may still be populating its text on this frame.
        // Keep the captured packet until both representations can be compared.
        if (!dialog->m_szText) break;
        const auto textLength = strnlen(dialog->m_szText, 32768);
        if (textLength == 32768) {
            action = voiceDispatchFlow_.Cancel("Der angezeigte Dialog ist ung\xC3\xBC" "ltig.");
            QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} " + action.notice); break;
        }
        pendingVoiceDispatchDialogs_.erase(pendingVoiceDispatchDialogs_.begin());
        const auto validatedContext = CaptureVoiceDispatchContext();
        const auto targetId = voiceDispatchFlow_.PlayerId();
        const auto targetName = voiceDispatchFlow_.PlayerName();
        const std::string caption(dialog->m_szCaption, strnlen(dialog->m_szCaption, 65));
        if (VoiceCaption(caption) != VoiceCaption(event.caption.substr(0, 64))
            || VoiceGameText(std::string(dialog->m_szText, textLength)) != VoiceGameText(event.text)) {
            action = voiceDispatchFlow_.Cancel("Der angezeigte Dialog hat sich ge\xC3\xA4ndert.");
        } else {
            action = voiceDispatchFlow_.OnDialog(validatedContext,
                {event.id, event.style, VoiceGameText(event.caption), VoiceGameText(event.text)}, static_cast<std::uint32_t>(now));
        }
        if (action.kind == keybinder::VoiceDispatchAction::Kind::Cancelled) {
            QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} " + action.notice); break;
        }
        if (action.kind == keybinder::VoiceDispatchAction::Kind::SelectOffence
            || action.kind == keybinder::VoiceDispatchAction::Kind::SubmitPlayer) {
            // A setting, AFK flag, duty status, session, or target may change
            // between receiving the dialog and dispatching its response.
            const auto current = CaptureVoiceDispatchContext();
            const auto target = std::find_if(current.players.begin(), current.players.end(),
                [&](const auto& entry) { return entry.first == targetId && entry.second == targetName; });
            const auto targetCount = std::count_if(current.players.begin(), current.players.end(),
                [&](const auto& entry) { return entry.first == targetId; });
            if (!current.connected || !current.police || !current.foreground
                || current.session != validatedContext.session || target == current.players.end() || targetCount != 1) {
                voiceDispatchFlow_.Reset();
                QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Wanted-Vergabe abgebrochen.");
                break;
            }
            keybinder::SpeedTicketAction outgoing;
            outgoing.kind = action.kind == keybinder::VoiceDispatchAction::Kind::SelectOffence
                ? keybinder::SpeedTicketAction::Kind::SelectRow : keybinder::SpeedTicketAction::Kind::SubmitInput;
            outgoing.dialogId = action.dialogId; outgoing.row = action.row; outgoing.input = action.input;
            if (!SendSpeedDialogChoice(outgoing)) {
                voiceDispatchFlow_.Reset();
                QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Wanted-Vergabe abgebrochen: Dialogantwort fehlgeschlagen.");
                break;
            }
        }
    }
    if (!voiceDispatchFlow_.IsActive()) ClearVoiceDispatchDialogs();
}
