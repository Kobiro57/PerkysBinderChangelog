/*
    NLBinder - SA-MP 0.3.DL Keybinder Plugin
    Built with plugin-sdk, SAMP-API, RakHook, and Dear ImGui
*/
#include "../include/plugin-sdk/shared/plugin.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include <windows.h>

#include "safetyhook.hpp"

#include "../include/imgui-1.92.7/imgui.h"

#include "../include/ActionExecutor.h"
#include "../include/CrosshairSwitcher.h"
#include "../include/Hitmarker.h"
#include "../include/HitmarkerRenderer.h"
#include "../include/HitsoundPlayer.h"
#include "../include/ImGuiOverlay.h"
#include "../include/GpsManager.h"
#include "../include/SpraysNavigator.h"
#include "../include/WaypointTour.h"
#include "../include/SprayAccess.h"
#include "../include/ClaimSpots.h"
#include "../include/FactionAccess.h"
#include "../include/ForumBrowser.h"
#include "../include/DrugUseTracker.h"
#include "../include/LocalFactionAccess.h"
#include "../include/NearbyWantedLabels.h"
#include "../include/InputManager.h"
#include "../include/InterfaceEditor.h"
#include "../include/NativeHudEditor.h"
#include "../include/KeybindManager.h"
#include "../include/Logger.h"
#include "../include/MainWindowUI.h"
#include "../include/OnlinePlayerInfoService.h"
#include "../include/OnlineDataManager.h"
#include "../include/OnlineEventDetector.h"
#include "../include/OnlineOverlayController.h"
#include "../include/OnlineOverlayRenderer.h"
#include "../include/PersistentPaths.h"
#include "../include/ReconnectManager.h"
#include "../include/QuickMap.h"
#include "../include/ResourceIds.h"
#include "../include/RssFeedManager.h"
#include "../include/RssTrackerUI.h"
#include "../include/SAMPBridge.h"
#include "../include/SquareMap.h"
#include "../include/HudSpriteManager.h"
#include "../include/WeaponIconManager.h"
#include "../include/SettingsManager.h"
#include "../include/SpeedometerManager.h"
#include "../include/SpeedometerUI.h"
#include "../include/TextDrawAdapter.h"
#include "../include/ToastNotification.h"
#include "../include/TextureManager.h"
#include "../include/ThemeManager.h"
#include "../include/Version.h"
#include "../include/VoiceEngine.h"
#include "../include/VoiceWantedCatalog.h"
#include "../include/VoiceConfirmationLatch.h"
#include "../include/VoiceActionPolicy.h"

using namespace plugin;

// Global shutdown phase tracking for crash diagnostics
// 0=running, 1=exit_started, 2=shutdown_event, 3=shutdown_complete
std::atomic<int> g_shutdown_phase{0};

namespace {
struct VoiceRuntimeState {
    keybinder::VoiceEngine* engine = nullptr;
    std::uint64_t generation = 0;
    bool pressed = false;
    bool pttArmed = false;
    bool waiting = false;
    bool micTest = false;
    bool micHeld = false;
    bool confirmRequested = false;
    keybinder::VoiceConfirmationLatch confirmLatch;
    bool cancelRequested = false;
    std::atomic<bool> afk{false};
    std::atomic<bool> onDuty{false};
    std::string session;
    std::string knownSession;
    std::string status;
    std::string recognized;
    int recognizedConfidence = -2;
    bool recognizedProposal = false;
    std::string bind;
    std::vector<std::string> dispatchTargets;
    std::vector<std::string> dispatchOffences;
    float level = 0.0f;
    unsigned long long visibleUntil = 0;
};
VoiceRuntimeState g_voice;

bool EqualVoiceText(const std::string& left, const std::string& right) {
    auto wide = [](const std::string& text) {
        if (text.empty() || text.size() > 1024) return std::wstring{};
        const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), nullptr, 0);
        if (n <= 0) return std::wstring{};
        std::wstring result(n, L'\0');
        if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()), result.data(), n)) return std::wstring{};
        return result;
    };
    const auto a = wide(left), b = wide(right);
    return !a.empty() && !b.empty() && CompareStringOrdinal(a.data(), static_cast<int>(a.size()),
        b.data(), static_cast<int>(b.size()), TRUE) == CSTR_EQUAL;
}
std::string VoiceKeyName(int vk) {
    if (vk >= 'A' && vk <= 'Z') return std::string(1, static_cast<char>(vk));
    if (vk >= VK_F1 && vk <= VK_F24) return "F" + std::to_string(vk - VK_F1 + 1);
    const UINT scan = MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC);
    wchar_t buffer[64]{};
    if (!scan || !GetKeyNameTextW(static_cast<LONG>(scan << 16), buffer, 64)) return "Taste " + std::to_string(vk);
    const int size = WideCharToMultiByte(CP_UTF8, 0, buffer, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) return "Taste " + std::to_string(vk);
    std::string value(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, buffer, -1, value.data(), size, nullptr, nullptr);
    value.pop_back();
    return value;
}
}

static LPTOP_LEVEL_EXCEPTION_FILTER g_original_exception_filter = nullptr;
static std::string g_crashLogPath;

static bool IsAbsolutePath(const std::string& path) {
    if (path.size() >= 3 && std::isalpha(static_cast<unsigned char>(path[0])) && path[1] == ':' &&
        (path[2] == '\\' || path[2] == '/')) {
        return true;
    }

    return path.size() >= 2 && (path[0] == '\\' || path[0] == '/') && (path[1] == '\\' || path[1] == '/');
}

static LONG WINAPI KeybinderCrashHandler(EXCEPTION_POINTERS* ep) {
    // Try to log the crash (may fail if crash is severe)
    char crash_buf[512];
    snprintf(crash_buf, sizeof(crash_buf),
        "[CRASH] Exception code=0x%08lX addr=%p phase=%d thread=%lu",
        ep->ExceptionRecord->ExceptionCode,
        ep->ExceptionRecord->ExceptionAddress,
        g_shutdown_phase.load(),
        GetCurrentThreadId());
    
    // Output to debug string (always works even if file I/O fails)
    OutputDebugStringA(crash_buf);
    
    // Try file log
    if (!g_crashLogPath.empty() && IsAbsolutePath(g_crashLogPath)) {
        FILE* f = fopen(g_crashLogPath.c_str(), "a");
        if (f) {
            fprintf(f, "%s\n", crash_buf);
            fclose(f);
        }
    }
    
    if (g_original_exception_filter) {
        return g_original_exception_filter(ep);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void InstallCrashHandler() {
    g_original_exception_filter = SetUnhandledExceptionFilter(KeybinderCrashHandler);
}

static safetyhook::InlineHook* g_exit_process_hook = nullptr;
static safetyhook::InlineHook* g_terminate_process_hook = nullptr;

// SA-MP's /q calls TerminateProcess() which skips ALL cleanup:
// no DllMain DLL_PROCESS_DETACH, no destructors, no atexit.
// By hooking these we intercept the exit BEFORE teardown begins
// and mark the shutdown phase while the CRT is still alive.
// We do NOT attempt full cleanup here — just mark phase so
// destructors know to skip work if DLL_PROCESS_DETACH fires later.

namespace {

void ApplyConfiguredInterfaceEditorSettings(const keybinder::SettingsManager& settingsManager,
                                            keybinder::InterfaceEditor& interfaceEditor) {
    auto& presets = interfaceEditor.GetPresets();
    for (auto& preset : presets) {
        preset = keybinder::InterfacePreset{};
    }

    const auto& savedPresets = settingsManager.Get().interface_editor_saved_presets;
    const std::size_t presetCount = (std::min)(presets.size(), savedPresets.size());
    for (std::size_t i = 0; i < presetCount; ++i) {
        presets[i] = savedPresets[i];
    }

    interfaceEditor.SetActivePreset(settingsManager.Get().interface_editor_active_preset_index);
}

std::string NormalizeUiOpenCommand(std::string command) {
    const std::size_t first = command.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) {
        return {};
    }

    const std::size_t last = command.find_last_not_of(" \t\n\r");
    command = command.substr(first, last - first + 1);

    while (!command.empty() && command.front() == '/') {
        command.erase(command.begin());
    }

    const std::size_t separator = command.find_first_of(" \t\n\r");
    if (separator != std::string::npos) {
        command.resize(separator);
    }

    std::transform(command.begin(), command.end(), command.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });

    return command;
}

bool MatchesConfiguredUiOpenCommand(const keybinder::Settings& settings, const std::string& command) {
    const std::string normalized = NormalizeUiOpenCommand(command);
    if (normalized.empty()) {
        return false;
    }

    if (normalized == NormalizeUiOpenCommand(settings.ui_open_command_primary)) {
        return true;
    }

    const std::string secondary = NormalizeUiOpenCommand(settings.ui_open_command_secondary);
    return !secondary.empty() && normalized == secondary;
}

std::string TruncateForSampChat(std::string text, std::size_t maxLength) {
    if (text.size() <= maxLength) {
        return text;
    }

    if (maxLength <= 3) {
        return text.substr(0, maxLength);
    }

    text.resize(maxLength - 3);
    text += "...";
    return text;
}

std::string NormalizeSingleLineText(std::string text) {
    std::replace(text.begin(), text.end(), '\r', ' ');
    std::replace(text.begin(), text.end(), '\n', ' ');
    return text;
}

std::string NormalizeCommandArgument(std::string value) {
    const std::size_t first = value.find_first_not_of(" \t\n\r");
    if (first == std::string::npos) {
        return {};
    }

    const std::size_t last = value.find_last_not_of(" \t\n\r");
    value = value.substr(first, last - first + 1);
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

std::string BuildRssChatNotification(const keybinder::RssToastData& item) {
    const std::string author = NormalizeSingleLineText(item.author.empty() ? "Unbekannt" : item.author);
    const std::string title = NormalizeSingleLineText(item.title.empty() ? "Unbekanntes Thema" : item.title);
    return TruncateForSampChat("{FF8C00}[Forum] {FFFFFF}Neuer Post von {55AAFF}" + author + " {FFFFFF}im Thema {FFCC00}" + title, 144);
}

std::string BuildTextDrawDumpPath() {
    std::time_t now = std::time(nullptr);
    std::tm localTime = {};
    localtime_s(&localTime, &now);

    char fileName[64] = {};
    std::snprintf(
        fileName,
        sizeof(fileName),
        "textdraw_dump_%04d%02d%02d_%02d%02d%02d.txt",
        localTime.tm_year + 1900,
        localTime.tm_mon + 1,
        localTime.tm_mday,
        localTime.tm_hour,
        localTime.tm_min,
        localTime.tm_sec);

    std::string root = keybinder::PersistentPaths::EnsureLayout();
    if (root.empty()) {
        root = keybinder::PersistentPaths::RootDir();
    }

    if (root.empty()) {
        return fileName;
    }

    return root + "\\" + fileName;
}

} // namespace

class Keybinder;
static void DoEmergencyShutdown();

static void WINAPI HookedExitProcess(UINT uExitCode) {
    DoEmergencyShutdown();

    auto original = g_exit_process_hook->original<void(WINAPI*)(UINT)>();
    original(uExitCode);
}

static BOOL WINAPI HookedTerminateProcess(HANDLE hProcess, UINT uExitCode) {
    bool is_self = (hProcess == GetCurrentProcess());
    if (!is_self) {
        DWORD target_pid = GetProcessId(hProcess);
        is_self = (target_pid == GetCurrentProcessId());
    }

    if (is_self) {
        // If shutdown already done, pass through. ExitProcess internally calls
        // TerminateProcess — converting back would cause a loop.
        if (g_shutdown_phase.load() >= 3) {
            auto original = g_terminate_process_hook->original<BOOL(WINAPI*)(HANDLE, UINT)>();
            return original(hProcess, uExitCode);
        }

        DoEmergencyShutdown();

        // Convert hard TerminateProcess → graceful ExitProcess.
        // TerminateProcess skips DLL cleanup; ExitProcess triggers
        // proper DLL_PROCESS_DETACH for all DLLs.
        ExitProcess(0);
    }

    auto original = g_terminate_process_hook->original<BOOL(WINAPI*)(HANDLE, UINT)>();
    return original(hProcess, uExitCode);
}

static void InstallExitHooks() {
    HMODULE kernel32 = GetModuleHandleA("kernel32.dll");
    if (!kernel32) {
        return;
    }
    
    auto* exit_proc = reinterpret_cast<void*>(GetProcAddress(kernel32, "ExitProcess"));
    if (exit_proc) {
        auto hook = safetyhook::InlineHook::create(exit_proc, reinterpret_cast<void*>(&HookedExitProcess));
        if (hook) {
            g_exit_process_hook = new safetyhook::InlineHook(std::move(*hook));
        }
    }
    
    auto* terminate_proc = reinterpret_cast<void*>(GetProcAddress(kernel32, "TerminateProcess"));
    if (terminate_proc) {
        auto hook = safetyhook::InlineHook::create(terminate_proc, reinterpret_cast<void*>(&HookedTerminateProcess));
        if (hook) {
            g_terminate_process_hook = new safetyhook::InlineHook(std::move(*hook));
        }
    }
}

// Forward declare the suppression function (defined in ImGuiOverlay.cpp in keybinder namespace)
namespace keybinder {
void SuppressGameMouseInput();
void RestoreGameMouseInput();
}

class Keybinder {
public:
    static void ExportKillTrackerStateToSettings() {
        auto weaponStats = bridge_.ExportWeaponStats();
        std::vector<keybinder::WeaponStatsData> wsData;
        for (const auto& [wid, dmg, kc] : weaponStats) {
            keybinder::WeaponStatsData ws;
            ws.weaponId = wid;
            ws.totalDamage = dmg;
            ws.killCount = kc;
            wsData.push_back(ws);
        }
        settingsManager_.SetWeaponStats(wsData);

        auto recentKills = bridge_.ExportRecentKills();
        std::vector<keybinder::KillEventData> keData;
        for (const auto& [victim, wid, ts, dmg] : recentKills) {
            keybinder::KillEventData ke;
            ke.victim = victim;
            ke.weaponId = wid;
            ke.timestamp = ts;
            ke.damageDealt = dmg;
            keData.push_back(ke);
        }
        settingsManager_.SetRecentKills(keData);

        auto recentDeaths = bridge_.ExportRecentDeaths();
        std::vector<keybinder::DeathEventData> deData;
        for (const auto& [killer, wid, ts] : recentDeaths) {
            keybinder::DeathEventData de;
            de.killer = killer;
            de.weaponId = wid;
            de.timestamp = ts;
            deData.push_back(de);
        }
        settingsManager_.SetRecentDeaths(deData);
        settingsManager_.SetKillCount(bridge_.ExportKillCount());
        settingsManager_.SetDeathCount(bridge_.ExportDeathCount());
    }

    // Called from TerminateProcess/ExitProcess hooks BEFORE any teardown.
    // CRT is fully alive here, all state is valid. This is our ONLY chance
    // to save config and log when SA-MP calls TerminateProcess on /q.
    static void EmergencyShutdown() {
        if (g_shutdown_phase.load() >= 2) {
            return;
        }
        
        // Phase 4 is emergency-only: save state and disable feature callbacks,
        // but avoid hook teardown while SA-MP is exiting via TerminateProcess.
        g_shutdown_phase.store(4);
        keybinder::NearbyWantedLabels::Shutdown(false);
        
        // Save keybinds + settings (CRT is alive, file I/O works)
        keybinder::Logger::Info("=== NLBinder emergency shutdown (TerminateProcess intercepted) ===");

        // Export kill tracker data to unified config before emergency save.
        // JobTracker persistence is flushed by bridge_.Shutdown() into jobs_data.json.
        ExportKillTrackerStateToSettings();

        rssFeedManager_.Shutdown();
        onlinePlayerInfoService_.Shutdown();
        onlineDataManager_.Shutdown();

        keybinder::Logger::Info("Saving %zu keybind(s) and settings", keybindManager_.Count());
        if (!keybindManager_.Save(&settingsManager_)) {
            keybinder::Logger::Error("Failed to save config on emergency shutdown");
        }

        nativeHudEditor_.Shutdown();
        interfaceEditor_.Shutdown();
        interfaceEditor_.RestoreOriginalValues();
        onlineOverlayRenderer_.Shutdown();
        onlineOverlayController_.Shutdown();
        drugUseTracker_.Reset();
        drugTimerPlayerName_.clear();
        onlineEventDetector_.Shutdown();
        quickMap_.Shutdown();
        claimsSessionIdentity_.clear();
        speedometerManager_.Shutdown();
        textDrawAdapter_.Shutdown();
        
        // Shut down SAMPBridge (removes RakHook, command hooks)
        hitsoundPlayer_.Shutdown();
        weaponIconManager_.Shutdown();
        textureManager_.ReleaseAll();
        bridge_.Shutdown();
        
        // DO NOT shut down ImGuiOverlay here. We convert TerminateProcess→ExitProcess(0)
        // which triggers proper DLL_PROCESS_DETACH for all DLLs. Attempting to remove
        // hooks during emergency shutdown risks crashing other hook chains (SpecialK, etc.)
        // that share the same hook targets. The OS reclaims all resources on process exit.

        keybinder::Logger::Info("NLBinder emergency shutdown complete");
        g_shutdown_phase.store(3);
        keybinder::Logger::Shutdown();
    }
    
    Keybinder() {
        g_crashLogPath.clear();

        const std::string layoutRoot = keybinder::PersistentPaths::EnsureLayout();
        if (IsAbsolutePath(layoutRoot)) {
            const std::string crashLogPath = keybinder::PersistentPaths::CrashLogFile();
            if (IsAbsolutePath(crashLogPath)) {
                g_crashLogPath = crashLogPath;
            } else {
                OutputDebugStringA("NLBinder: persistent crash log path unavailable; crash file logging disabled.\n");
            }

            const std::string logPath = keybinder::PersistentPaths::LogFile();
            if (IsAbsolutePath(logPath)) {
                keybinder::Logger::Initialize(logPath.c_str());
            } else {
                OutputDebugStringA("NLBinder: persistent log path unavailable; file logging disabled.\n");
            }
        } else {
            OutputDebugStringA("NLBinder: failed to resolve or create persistent layout; file logging disabled.\n");
        }

        // Install crash handler FIRST before any other initialization
        InstallCrashHandler();
        
        // Hook ExitProcess/TerminateProcess to intercept exit before any teardown.
        // SA-MP's /q may call TerminateProcess which skips DLL_PROCESS_DETACH entirely.
        InstallExitHooks();
        
        // Enable info logging (change to Debug for verbose output)
        keybinder::Logger::SetMinLevel(keybinder::LogLevel::Info);
        
        keybinder::Logger::Info("NLBinder v." NLBINDER_VERSION " by " NLBINDER_CREDITS " - SA-MP 0.3.DL Keybinder starting up");
        keybinder::Logger::Info("Crash handler installed");

        if (!keybindManager_.Load(&settingsManager_)) {
            keybinder::Logger::Warning("Config load failed or corrupt; starting with empty keybind set");
        } else {
            keybinder::Logger::Info("Loaded %zu keybind(s) from unified config", keybindManager_.Count());
        }

        ApplyConfiguredInterfaceEditorSettings(settingsManager_, interfaceEditor_);

        bridge_.SetKillTrackerEnabled(settingsManager_.Get().kill_tracker_enabled);
        bridge_.SetKillTrackerLocalKillMessageEnabled(settingsManager_.Get().kill_tracker_local_kill_message_enabled);
        bridge_.SetKillTrackerLocalDeathMessageEnabled(settingsManager_.Get().kill_tracker_local_death_message_enabled);
        bridge_.SetKillTrackerServerKillMessageEnabled(settingsManager_.Get().kill_tracker_server_kill_message_enabled);
        bridge_.SetKillTrackerServerDeathMessageEnabled(settingsManager_.Get().kill_tracker_server_death_message_enabled);
        bridge_.SetKillTrackerTrackDamage(settingsManager_.Get().kill_tracker_track_damage);
        bridge_.SetKillTrackerLocalKillMessageTemplate(settingsManager_.Get().kill_tracker_local_kill_message_template);
        bridge_.SetKillTrackerLocalDeathMessageTemplate(settingsManager_.Get().kill_tracker_local_death_message_template);
        bridge_.SetKillTrackerServerKillMessageTemplate(settingsManager_.Get().kill_tracker_server_kill_message_template);
        bridge_.SetKillTrackerServerDeathMessageTemplate(settingsManager_.Get().kill_tracker_server_death_message_template);
        bridge_.SetAutoHudScaleFix(settingsManager_.Get().auto_hudscalefix);
        bridge_.SetAutoEngineStart(settingsManager_.Get().auto_engine_start);
        bridge_.SetSettingsManager(&settingsManager_);
        bridge_.SetStatsSynchronizedCallback([&](const keybinder::ServerStatsSnapshot& snapshot) {
            settingsManager_.GetMutable().synchronized_player_stats = snapshot;
            ExportKillTrackerStateToSettings();
            return keybindManager_.Save(&settingsManager_);
        });
        textDrawAdapter_.SetSpeedometerEnabled(keybinder::speedometer::kCustomTachoAvailable && settingsManager_.Get().speedometer_enabled);
        textDrawAdapter_.Initialize();
        speedometerManager_.Initialize(&textDrawAdapter_, &bridge_);
        speedometerManager_.OnSettingsChanged(settingsManager_.Get().speedometer_enabled);
        interfaceEditor_.SetSettingsManager(&settingsManager_);
        interfaceEditor_.SetSAMPBridge(&bridge_);
        interfaceEditor_.SetOnRuntimePresetChanged([&]() {
            if (const auto* preset = interfaceEditor_.GetPreset(interfaceEditor_.GetActivePreset())) {
                nativeHudEditor_.SetLayout(preset->layout);
            }
            keybindManager_.Save(&settingsManager_);
        });
        interfaceEditor_.SetElementBoundsProvider([&](keybinder::HudElement element, float& x, float& y, float& width, float& height) {
            return nativeHudEditor_.GetElementBounds(element, x, y, width, height);
        });
        quickMap_.Initialize(&settingsManager_, &textureManager_, &bridge_);
        quickMap_.SetInputGateCallback([&]() {
            return overlay_.IsVisible();
        });
        quickMap_.SetRenderCallback([&]() {
            ImGuiViewport* viewport = ImGui::GetMainViewport();
            if (viewport == nullptr) {
                return;
            }

            const float scale = (std::max)(overlay_.GetCurrentScale(), 1.0f);
            const float padding = 24.0f * scale;
            const ImVec2 available(
                (std::max)(0.0f, viewport->Size.x - padding * 2.0f),
                (std::max)(0.0f, viewport->Size.y - padding * 2.0f));
            if (available.x <= 0.0f || available.y <= 0.0f) {
                return;
            }

            const float aspect = quickMap_.GetActiveMapAspectRatio();
            ImVec2 displaySize = available;
            if (displaySize.x / displaySize.y > aspect) {
                displaySize.x = displaySize.y * aspect;
            } else {
                displaySize.y = displaySize.x / aspect;
            }

            const ImVec2 displayPos(
                viewport->Pos.x + (viewport->Size.x - displaySize.x) * 0.5f,
                viewport->Pos.y + (viewport->Size.y - displaySize.y) * 0.5f);

            quickMap_.Render(ImGui::GetForegroundDrawList(), displayPos, displaySize);
        });

        {
            std::vector<std::tuple<int, float, int>> weaponStats;
            for (const auto& ws : settingsManager_.Get().kill_tracker_weapon_stats) {
                weaponStats.emplace_back(ws.weaponId, ws.totalDamage, ws.killCount);
            }
            bridge_.ImportWeaponStats(weaponStats);

            std::vector<std::tuple<std::string, int, std::time_t, float>> recentKills;
            for (const auto& kill : settingsManager_.Get().kill_tracker_recent_kills) {
                recentKills.emplace_back(kill.victim, kill.weaponId, kill.timestamp, kill.damageDealt);
            }
            bridge_.ImportRecentKills(recentKills);

            std::vector<std::tuple<std::string, int, std::time_t>> recentDeaths;
            for (const auto& death : settingsManager_.Get().kill_tracker_recent_deaths) {
                recentDeaths.emplace_back(death.killer, death.weaponId, death.timestamp);
            }
            bridge_.ImportRecentDeaths(recentDeaths);
            bridge_.ImportKillCount(settingsManager_.Get().kill_tracker_kill_count);
            bridge_.ImportDeathCount(settingsManager_.Get().kill_tracker_death_count);

            keybinder::Logger::Info("Imported %zu weapon stats, %zu recent kills, %zu recent deaths from config",
                weaponStats.size(), recentKills.size(), recentDeaths.size());
        }

        overlay_.SetSettingsManager(&settingsManager_);
        overlay_.SetSAMPBridge(&bridge_);

        crosshairSwitcher_.ApplySettings(settingsManager_.Get());
        squareMap_.ApplySettings(settingsManager_.Get());
        hudSpriteManager_.ApplySettings(settingsManager_.Get());
        weaponIconManager_.ApplySettings(settingsManager_.Get());

        hitmarker_.ApplySettings(settingsManager_.Get());

        hitsoundPlayer_.ApplySettings(settingsManager_.Get());

        executor_.SetSAMPBridge(&bridge_);
        executor_.SetGameDataProvider(&bridge_);
        inputManager_.SetKeybindManager(&keybindManager_);
        inputManager_.SetActionExecutor(&executor_);
        inputManager_.SetSAMPBridge(&bridge_);
        inputManager_.SetImGuiOverlay(&overlay_);
        inputManager_.SetQuickMapVisibleCallback([&]() {
            return quickMap_.IsVisible() || interfaceEditor_.IsElementMoveModeActive() || gps_.IsListOpen() || sprays_.IsOpen() || forumBrowser_.IsOpen();
        });
        overlay_.SetEarlyKeybindHandler([&](int key, bool keyDown) {
            const auto& settings = settingsManager_.Get();
            // Stop the audio request at the window's key-up event instead of
            // waiting for the next HUD frame, which can stall when minimized.
            const bool releasedModifier = (settings.voice_ptt_alt && (key == VK_MENU || key == VK_LMENU || key == VK_RMENU))
                || (settings.voice_ptt_ctrl && (key == VK_CONTROL || key == VK_LCONTROL || key == VK_RCONTROL))
                || (settings.voice_ptt_shift && (key == VK_SHIFT || key == VK_LSHIFT || key == VK_RSHIFT));
            if (!keyDown && g_voice.pressed && (key == settings.voice_ptt_key || releasedModifier)) {
                g_voice.pressed = false;
                if (g_voice.engine && g_voice.generation && settings.voice_enabled && VoiceInputAvailable()) {
                    g_voice.engine->StopListening();
                    g_voice.waiting = true;
                    g_voice.status = "Verarbeite Sprachbefehl ...";
                    g_voice.visibleUntil = GetTickCount64() + 5000;
                } else {
                    if (g_voice.engine) g_voice.engine->CancelListening();
                    g_voice.waiting = false; g_voice.generation = 0;
                }
            }
            if (keyDown && bridge_.GetVoiceDispatchFlow().GetStage() == keybinder::VoiceDispatchFlow::Stage::AwaitConfirmation
                && VoiceInputAvailable() && (key == settings.voice_dispatch_confirm_key || key == VK_ESCAPE)) {
                if (key == VK_ESCAPE) g_voice.cancelRequested = true;
                else if (key != settings.ui_toggle_hotkey && key != settings.quickmap_hotkey
                    && g_voice.confirmLatch.Press(true)) g_voice.confirmRequested = true;
                inputManager_.ConsumeEarlyKeyEvent(key);
                return true;
            }
            if (keyDown && settings.voice_enabled && key == settings.voice_ptt_key
                && VoiceModifiersDown() && VoiceInputAvailable()) {
                inputManager_.ConsumeEarlyKeyEvent(key);
                return true;
            }
            return inputManager_.HandleEarlyKeyEvent(key, keyDown);
        });
        overlay_.SetFocusLostHandler([&]() {
            inputManager_.ClearTransientInputState();
            g_voice.micHeld = false;
            mainWindowUI_.StopVoiceMicTest();
            if (g_voice.engine) g_voice.engine->CancelListening();
            g_voice.pressed = g_voice.waiting = false;
            g_voice.pttArmed = false;
            g_voice.micTest = false;
            g_voice.generation = 0;
        });

        mainWindowUI_.SetKeybindManager(&keybindManager_);
        mainWindowUI_.SetSettingsManager(&settingsManager_);
        mainWindowUI_.SetSAMPBridge(&bridge_);
        bridge_.SetVoiceDispatchAccessProvider([]() {
            const auto& s = settingsManager_.Get();
            return s.voice_enabled && s.voice_dispatch_enabled
                && !g_voice.afk.load(std::memory_order_acquire)
                && (!s.voice_dispatch_duty_only || g_voice.onDuty.load(std::memory_order_acquire));
        });
        mainWindowUI_.SetVoiceDevicesRefreshCallback([]() {
            if (EnsureVoiceEngine()) g_voice.engine->RefreshDevices();
        });
        mainWindowUI_.SetVoiceMicTestCallback([](bool held) {
            if (held && !g_voice.micHeld && !g_voice.pressed && !g_voice.waiting) {
                if (!EnsureVoiceEngine()) return;
                g_voice.micTest = g_voice.micHeld = true;
                g_voice.recognized.clear(); g_voice.bind.clear(); g_voice.level = 0.0f;
                g_voice.recognizedConfidence = -2; g_voice.recognizedProposal = false;
                g_voice.generation = g_voice.engine->StartListening({"eins", "zwei", "drei"}, settingsManager_.Get().voice_mic_id);
                g_voice.status = "Mikrofontest läuft ...";
            } else if (!held && g_voice.micHeld) {
                g_voice.micHeld = false;
                if (g_voice.engine) g_voice.engine->StopListening();
                g_voice.waiting = true;
                g_voice.visibleUntil = GetTickCount64() + 5000;
            }
        });
        bridge_.SetEngineInputBlockedCallback([&]() {
            return overlay_.IsVisible() || quickMap_.IsVisible()
                || onlineOverlayRenderer_.IsPersistentOverlayMoveModeActive()
                || interfaceEditor_.IsElementMoveModeActive() || gps_.IsListOpen() || sprays_.IsOpen() || forumBrowser_.IsOpen();
        });
        mainWindowUI_.SetHitmarker(&hitmarker_);
        mainWindowUI_.SetHitsoundPlayer(&hitsoundPlayer_);
        mainWindowUI_.SetCrosshairSwitcher(&crosshairSwitcher_);
        mainWindowUI_.SetSquareMap(&squareMap_);
        mainWindowUI_.SetHudSpriteManager(&hudSpriteManager_);
        mainWindowUI_.SetWeaponIconManager(&weaponIconManager_);
        mainWindowUI_.SetInterfaceEditor(&interfaceEditor_);
        mainWindowUI_.SetInterfaceMoveRequestedCallback([&]() {
            onlineOverlayRenderer_.SetPersistentOverlayMoveMode(false);
            quickMap_.Hide();
            // Keep the same owner as Online's persistent move mode. The
            // auxiliary interaction already suppresses the main menu rendering.
        });
        mainWindowUI_.SetRssFeedManager(&rssFeedManager_);
        mainWindowUI_.SetOnlineDataManager(&onlineDataManager_);
        mainWindowUI_.SetOnlineOverlayController(&onlineOverlayController_);
        mainWindowUI_.SetOnlineOverlayRenderer(&onlineOverlayRenderer_);
        mainWindowUI_.SetOnlineEventDetector(&onlineEventDetector_);
        mainWindowUI_.SetSpeedometerManager(&speedometerManager_);
        mainWindowUI_.SetTextureManager(&textureManager_);
        mainWindowUI_.SetDeviceGetter([&]() {
            return overlay_.GetDevice();
        });
        mainWindowUI_.OnKeybindsChanged([this]() {
            keybindManager_.Save(&settingsManager_);
        });
        overlay_.SetMainWindowUI(&mainWindowUI_);

        bridge_.SetHitmarkerDamageCallback([&](const killtracker::DamageEvent& event) {
            hitmarker_.OnDamageEvent(event);
        });
        bridge_.SetHitsoundDamageCallback([&](const killtracker::DamageEvent& event) {
            hitsoundPlayer_.OnDamageEvent(event);
        });
        bridge_.SetHitsoundIncomingCallback([&]() {
            hitsoundPlayer_.OnIncomingDamage();
        });
        bridge_.SetHitmarkerKillCallback([&](const killtracker::KillEvent& event) {
            hitmarker_.OnKillEvent(event);
        });

        overlay_.SetHitmarkerRenderCallback([&]() {
            hitmarker_.Update();
            hitmarkerRenderer_.RenderMarkers(hitmarker_.GetActiveMarkers(), &textureManager_,
                                             overlay_.GetDevice());
            hitsoundPlayer_.Update();
        });
        overlay_.SetToastRenderCallback([&]() {
            toastNotification_.Render(ImGui::GetForegroundDrawList(), overlay_.GetCurrentScale());
        });
        overlay_.SetQuickMapRenderCallback([&]() {
            quickMap_.Render();
            gps_.Render();
            sprays_.Render();
            forumBrowser_.Render(overlay_.GetDevice());
        });
        overlay_.SetQuickMapWheelCaptureCallback([&]() {
            return quickMap_.WantsMouseWheelCapture();
        });
        overlay_.SetQuickMapWheelHandlerCallback([&](float delta) {
            quickMap_.OnMouseWheel(static_cast<int>(delta));
        });
        overlay_.SetVitalStatsRenderCallback([&]() {
            interfaceEditor_.RenderVitalStatsNumbers(ImGui::GetForegroundDrawList(), overlay_.IsVisible(), overlay_.GetCurrentScale());
            interfaceEditor_.RenderElementMoveMode(ImGui::GetForegroundDrawList(), overlay_.GetCurrentScale());
        });
        overlay_.SetSpeedometerRenderCallback([&]() {
            const keybinder::Settings& settings = settingsManager_.Get();
            if (!keybinder::speedometer::kCustomTachoAvailable || !settings.speedometer_enabled) {
                return;
            }
            const keybinder::speedometer::SpeedometerStyle style = keybinder::speedometer::ParseSpeedometerStyle(settings.speedometer_style);
            speedometerUI_.Render(speedometerManager_.GetState(), style);
        });

        onlineOverlayRenderer_.Initialize(&settingsManager_, &onlineDataManager_);
        onlineOverlayRenderer_.SetQuickMapVisibleCallback([&]() {
            return quickMap_.IsVisible();
        });
        onlineOverlayRenderer_.SetOverlayVisibleCallback([&]() {
            return overlay_.IsVisible();
        });
        onlineOverlayRenderer_.SetInputGateCallback([&]() {
            return bridge_.IsChatOpen() || bridge_.IsDialogOpen() || bridge_.IsCursorActive();
        });
        keybinder::NearbyWantedLabels::SetEnabledProvider([&]() {
            const auto& settings = settingsManager_.Get();
            return settings.online_enabled && settings.online_wanted_overlay_enabled
                && !overlay_.IsVisible() && !quickMap_.IsVisible() && !forumBrowser_.IsOpen();
        });
        overlay_.SetOnlineQuickOverlayRenderCallback([&]() {
            onlineOverlayRenderer_.Render();
            onlineOverlayRenderer_.RenderPersistentOverlays();
            RenderVoice();
            const auto& settings = settingsManager_.Get();
            keybinder::NearbyWantedLabels::Render(bridge_, onlineDataManager_,
                settings.online_enabled && settings.online_wanted_overlay_enabled
                && !overlay_.IsVisible() && !quickMap_.IsVisible() && !forumBrowser_.IsOpen());
        });
        onlineOverlayRenderer_.SetSettingsPersistCallback([&]() {
            keybindManager_.Save(&settingsManager_);
        });
        overlay_.SetAuxiliaryInteractionActiveCallback([&]() {
            return onlineOverlayRenderer_.IsPersistentOverlayMoveModeActive()
                || interfaceEditor_.IsElementMoveModeActive() || mainWindowUI_.IsVoiceMoveModeActive()
                || gps_.IsListOpen() || sprays_.IsOpen() || forumBrowser_.IsOpen();
        });
        overlay_.SetAuxiliaryInteractionCancelCallback([&]() {
            onlineOverlayRenderer_.SetPersistentOverlayMoveMode(false);
            interfaceEditor_.FinishElementMove();
            mainWindowUI_.StopVoiceMoveMode();
            keybindManager_.Save(&settingsManager_);
            gps_.CloseList(); sprays_.Close(); forumBrowser_.Close();
            inputManager_.ClearTransientInputState();
        });
        overlay_.SetAuxiliaryKeyboardCaptureCallback([&]() { return gps_.IsListOpen() || sprays_.IsOpen() || forumBrowser_.IsOpen(); });
        overlay_.SetAuxiliaryWindowMessageCallback([&](HWND window, UINT message, WPARAM key, LPARAM native) {
            return forumBrowser_.HandleWindowMessage(window, message, key, native);
        });
        gps_.Initialize(keybinder::PersistentPaths::RootDir() + "\\gps.xml",
            [&](const std::string& text) { bridge_.QueueLocalMessage(text); },
            [&](keybinder::GpsPosition& position) { return keybinder::ReadGpsPlayerPosition(&bridge_, position); },
            [&](const keybinder::GpsEntry* target) { keybinder::RenderGpsDestination(target); });
        const std::string sprayStorageRoot = keybinder::PersistentPaths::RootDir();
        sprays_.Initialize(&gps_, [&](const std::string& text) { bridge_.QueueLocalMessage(text); },
            [&](keybinder::GpsPosition& position) { return keybinder::ReadGpsPlayerPosition(&bridge_, position); },
            []() { return CurrentSpraysSession(); }, sprayStorageRoot.empty()
                ? std::string{} : sprayStorageRoot + "\\sprays.xml");
        sprayTour_.Initialize(&gps_, "Spray-Tour", "/sprayend", "F\xC3\xBC" "r diese Funktion ben\xC3\xB6" "tigst du eine Fraktion oder Gang.",
            [&](const std::string& text) { bridge_.QueueLocalMessage(text); },
            [&](keybinder::GpsPosition& position) { return keybinder::ReadGpsPlayerPosition(&bridge_, position); },
            []() { return CurrentSpraysSession(); },
            []() -> const std::vector<keybinder::GpsEntry>& { return sprays_.Catalog().Entries(); });
        claimsTour_.Initialize(&gps_, "Claim-Tour", "/claimsend", "Du bist kein Mitglied der Red County Brotherhood.",
            [&](const std::string& text) { bridge_.QueueLocalMessage(text); },
            [&](keybinder::GpsPosition& position) { return keybinder::ReadGpsPlayerPosition(&bridge_, position); },
            []() { return CurrentFactionTourSession(keybinder::FactionRole::RedCountyBrotherhood); },
            []() -> const std::vector<keybinder::GpsEntry>& { return ClaimsTourPoints(); });
        gps_.SetArrivalCallback([&](const keybinder::GpsEntry& destination, std::uint64_t generation) {
            sprayTour_.OnArrival(destination, generation);
            claimsTour_.OnArrival(destination, generation);
        });
        forumBrowser_.Initialize(&settingsManager_, [&](const std::string& text) { bridge_.QueueLocalMessage(text); },
            [&]() { keybindManager_.Save(&settingsManager_); },
            [&](const std::string& command) {
                if (g_shutdown_phase.load() != 0) return false;
                return bridge_.SendCommand(command);
            });

        onlineEventDetector_.Initialize(&settingsManager_);
        onlineOverlayController_.Initialize(&settingsManager_, &onlineDataManager_);
        onlineOverlayController_.SetGameStateProvider([&]() {
            return keybinder::OnlineOverlayController::CaptureGameState(&bridge_);
        });
        onlineOverlayRenderer_.SetOverlayController(&onlineOverlayController_);
        bridge_.SetLocalFactionProvider([]() { return ResolveCurrentLocalFaction(); });
        bridge_.SetIncomingChatCallback([&](const std::string& text) {
            onlineEventDetector_.OnChatLine(text);
            if (RefreshDrugTimerSession()) {
                drugUseTracker_.ObserveChat(text, drugTimerPlayerName_, keybinder::DrugUseTracker::Clock::now());
            }
        });
        bridge_.SetIncomingServerChatCallback([&](const std::string& text) {
            if (text.find("SERVER: Du bist nun abwesend gemeldet.") != std::string::npos) g_voice.afk = true;
            if (text.find("SERVER: Du bist nun wieder anwesend gemeldet.") != std::string::npos) g_voice.afk = false;
            if (text.find("INFO: Du hast deinen Dienst (") != std::string::npos && text.find(") angetreten.") != std::string::npos) g_voice.onDuty = true;
            if (text.find("Du hast deinen Dienst beendet") != std::string::npos || text.find("Du bist nicht im Dienst.") != std::string::npos) g_voice.onDuty = false;
            onlineDataManager_.SetWantedSession(CurrentWantedSession());
            onlineDataManager_.ObserveWantedServerChat(text);
        });
        bridge_.SetWantedDetailsNeededProvider([&]() {
            const auto snapshot = onlineDataManager_.GetSnapshotCopy();
            if (!snapshot.IsWantedLive()) return true;
            for (const auto& player : snapshot.WantedPlayers())
                if (player.wanted > 0 && (!player.wantedLevel || !player.wantedCrimes)) return true;
            return false;
        });

        rssFeedManager_.Initialize();
        onlinePlayerInfoService_.Initialize();
        onlineDataManager_.Initialize();
        // SyncOnlineRuntimeContext will be called in drawHudEvent once bridge is ready

        bridge_.RegisterCommand("setgps", [&](const std::string& parameters) { gps_.Set(parameters); });
        bridge_.RegisterCommand("gpslist", [&](const std::string&) {
            sprays_.Close(); forumBrowser_.Close(); quickMap_.Hide(); overlay_.Hide();
            onlineOverlayRenderer_.SetPersistentOverlayMoveMode(false); interfaceEditor_.FinishElementMove();
            gps_.ShowList();
        });
        bridge_.RegisterCommand("delgpsall", [&](const std::string&) { gps_.RemoveAll(); });
        bridge_.RegisterCommand("gps", [&](const std::string&) { gps_.ShowHelp(); });
        bridge_.RegisterCommand("sprays", [&](const std::string& parameters) {
            if (parameters.find_first_not_of(" \t\r\n") != std::string::npos) {
                bridge_.QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Nutzung: /sprays");
                return;
            }
            if (!sprays_.Toggle() || !sprays_.IsOpen()) return;
            gps_.CloseList(); forumBrowser_.Close(); quickMap_.Hide(); overlay_.Hide();
            onlineOverlayRenderer_.SetPersistentOverlayMoveMode(false); interfaceEditor_.FinishElementMove();
            inputManager_.ClearTransientInputState();
        });
        bridge_.RegisterCommand("forum", [&](const std::string&) {
            gps_.CloseList(); sprays_.Close(); quickMap_.Hide(); overlay_.Hide();
            onlineOverlayRenderer_.SetPersistentOverlayMoveMode(false); interfaceEditor_.FinishElementMove();
            forumBrowser_.Toggle();
        });

        bridge_.RegisterCommand("spraytour", [&](const std::string& parameters) {
            if (parameters.find_first_not_of(" \t\r\n") != std::string::npos) {
                bridge_.QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Nutzung: /spraytour");
                return;
            }
            if (CurrentSpraysSession().empty()) {
                bridge_.QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} F\xC3\xBC" "r diese Funktion ben\xC3\xB6" "tigst du eine Fraktion oder Gang.");
                return;
            }
            if (sprayTour_.Start()) claimsTour_.Stop(false);
        });
        bridge_.RegisterCommand("sprayend", [&](const std::string& parameters) {
            if (parameters.find_first_not_of(" \t\r\n") != std::string::npos) {
                bridge_.QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Nutzung: /sprayend");
                return;
            }
            if (CurrentSpraysSession().empty()) {
                bridge_.QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} F\xC3\xBC" "r diese Funktion ben\xC3\xB6" "tigst du eine Fraktion oder Gang.");
                return;
            }
            sprayTour_.Stop();
        });
        bridge_.RegisterCommand("claimstour", [&](const std::string& parameters) {
            if (parameters.find_first_not_of(" \t\r\n") != std::string::npos) {
                bridge_.QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Nutzung: /claimstour");
                return;
            }
            if (CurrentFactionTourSession(keybinder::FactionRole::RedCountyBrotherhood).empty()) {
                bridge_.QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Du bist kein Mitglied der Red County Brotherhood.");
                return;
            }
            if (claimsTour_.Start()) sprayTour_.Stop(false);
        });
        bridge_.RegisterCommand("claimsend", [&](const std::string& parameters) {
            if (parameters.find_first_not_of(" \t\r\n") != std::string::npos) {
                bridge_.QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Nutzung: /claimsend");
                return;
            }
            if (CurrentFactionTourSession(keybinder::FactionRole::RedCountyBrotherhood).empty()) {
                bridge_.QueueLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Du bist kein Mitglied der Red County Brotherhood.");
                return;
            }
            claimsTour_.Stop();
        });

        bridge_.RegisterCommand("info", [&](const std::string& params) {
            const std::string username = keybinder::OnlinePlayerInfoService::NormalizeLookupName(params);
            if (username.empty()) {
                bridge_.SendLocalMessage("{33CCFF}[NLBinder]{FFFFFF} Nutzung: /info <username>");
                return;
            }

            onlinePlayerInfoService_.QueueLookup(username);
        });

        bridge_.RegisterCommand("reconnect", [&](const std::string& params) {
            if (params.find_first_not_of(" \t\r\n") != std::string::npos) {
                bridge_.SendLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Nutzung: /reconnect");
                return;
            }
            std::string error;
            if (!keybinder::RequestReconnect(settingsManager_.Get(), bridge_, [&]() {
                    ExportKillTrackerStateToSettings();
                    return keybindManager_.Save(&settingsManager_);
                }, error)) {
                bridge_.SendLocalMessage("{FF6600}[NL-BINDER]{FFFFFF} " + error);
            }
        });

        bridge_.RegisterCommand("claims", [&](const std::string&) {
            RefreshClaimsAccess(true);
            if (!quickMap_.ToggleClaims()) {
                bridge_.SendLocalMessage("{FF6600}[NL-BINDER]{FFFFFF} Du bist kein Mitglied der Red County Brotherhood.");
                return;
            }
            bridge_.SendLocalMessage(quickMap_.AreClaimsVisible()
                ? "{33CCFF}[NL-BINDER]{FFFFFF} Die 28 RCB-Flaggen werden auf der Quick Map angezeigt."
                : "{33CCFF}[NL-BINDER]{FFFFFF} Die RCB-Flaggen auf der Quick Map wurden ausgeblendet.");
        });

        bridge_.RegisterCommand("speed", [&](const std::string& params) {
            std::string error;
            if (!bridge_.RequestSpeedTicket(params, error))
                bridge_.SendLocalMessage("{FF6600}[NL-BINDER]{FFFFFF} " + error);
        });

        auto runTextDrawDump = [&](const std::string&) {
            const std::string outputPath = BuildTextDrawDumpPath();
            std::size_t count = 0;
            if (textDrawAdapter_.DumpAllTextDrawsToFile(outputPath, &count)) {
                const std::string message = "{33CCFF}[NLBinder]{FFFFFF} TextDraw-Dump gespeichert: "
                    + outputPath
                    + " ("
                    + std::to_string(count)
                    + " Einträge)";
                bridge_.SendLocalMessage(TruncateForSampChat(message, 144));
                return;
            }

            keybinder::Logger::Warning("[Main] TextDraw dump failed for path '%s'", outputPath.c_str());
            bridge_.SendLocalMessage("{FF3333}[NLBinder]{FFFFFF} TextDraw-Dump fehlgeschlagen.");
        };

        bridge_.RegisterCommand("textdrawdump", runTextDrawDump);
        bridge_.RegisterCommand("tddump", runTextDrawDump);

        auto runTextDrawDiagnostics = [&](const std::string& params) {
            const std::string mode = NormalizeCommandArgument(params);
            if (mode == "on" || mode == "start" || mode == "1" || mode == "true") {
                textDrawAdapter_.SetDiagnosticsEnabled(true);
                bridge_.SendLocalMessage("{33CCFF}[NLBinder]{FFFFFF} TextDraw-Diagnose aktiviert. Reproduzieren, dann /tddiag off.");
                return;
            }

            if (mode == "off" || mode == "stop" || mode == "0" || mode == "false") {
                const unsigned long count = textDrawAdapter_.GetDiagnosticsEventCount();
                textDrawAdapter_.SetDiagnosticsEnabled(false);
                bridge_.SendLocalMessage("{33CCFF}[NLBinder]{FFFFFF} TextDraw-Diagnose deaktiviert. Ereignisse: " + std::to_string(count));
                return;
            }

            const std::string status = textDrawAdapter_.IsDiagnosticsEnabled() ? "an" : "aus";
            bridge_.SendLocalMessage("{33CCFF}[NLBinder]{FFFFFF} Nutzung: /tddiag on|off (Status: " + status + ")");
        };

        bridge_.RegisterCommand("textdrawdiag", runTextDrawDiagnostics);
        bridge_.RegisterCommand("tddiag", runTextDrawDiagnostics);

        bridge_.SetSlashCommandInterceptor([&](const std::string& text) -> bool {
            keybinder::Logger::Info("[Main] Slash command interceptor called with text: '%s'", text.c_str());
            
            std::string command = text;
            if (!command.empty() && command[0] == '/') {
                command = command.substr(1);
            }
            
            std::size_t spacePos = command.find(' ');
            if (spacePos != std::string::npos) {
                command = command.substr(0, spacePos);
            }
            
            auto trim = [](std::string& s) {
                size_t start = s.find_first_not_of(" \t\n\r");
                if (start == std::string::npos) { s = ""; return; }
                size_t end = s.find_last_not_of(" \t\n\r");
                s = s.substr(start, end - start + 1);
            };
            trim(command);
            std::transform(command.begin(), command.end(), command.begin(), ::tolower);
            
            if (command.empty()) {
                return false;
            }

            if (MatchesConfiguredUiOpenCommand(settingsManager_.Get(), command)) {
                sprays_.Close();
                quickMap_.Hide();
                overlay_.Show();
                return true;
            }

            if (command == "info" || command == "reconnect" || command == "speed" || command == "setgps" || command == "gpslist" || command == "delgpsall" || command == "gps" || command == "sprays" || command == "spraytour" || command == "sprayend" || command == "claimstour" || command == "claimsend" || command == "forum") {
                return false;
            }
            
            const std::vector<size_t> matches = keybindManager_.GetBySlashCommand(command);
            if (matches.empty()) {
                return false;
            }

            std::vector<keybinder::Action> allActions;
            for (size_t index : matches) {
                const keybinder::Keybind* keybind = keybindManager_.Get(index);
                if (keybind == nullptr || !keybind->enabled) {
                    continue;
                }
                
                keybinder::Logger::Info("[Main] Slash command '/%s' triggered keybind '%s' (%zu actions)",
                    command.c_str(), keybind->name.c_str(), keybind->actions.size());
                
                if (!keybind->actions.empty()) {
                    allActions.insert(allActions.end(), keybind->actions.begin(), keybind->actions.end());
                }
            }
            
            if (!allActions.empty()) {
                executor_.Execute(allActions);
                return true;
            }
            
            return false;
        });
        
        auto RegisterKeybindSlashCommands = [&]() {
            std::vector<std::string> slashCommands;
            for (size_t i = 0; i < keybindManager_.Count(); ++i) {
                const auto* kb = keybindManager_.Get(i);
                if (kb != nullptr && !kb->slashCommand.empty()) {
                    slashCommands.push_back(kb->slashCommand);
                    keybinder::Logger::Info("[Main] Found slash command in keybind '%s': /%s", 
                        kb->name.c_str(), kb->slashCommand.c_str());
                }
            }
            bridge_.RegisterSlashCommands(slashCommands);
        };

        auto SyncOnlineRuntimeContext = [&]() {
            const std::string localPlayerName = bridge_.GetLocalPlayerName();
            onlineDataManager_.UpdateSettings(settingsManager_.Get().online_enabled, localPlayerName);
            mainWindowUI_.SetOnlineLocalPlayerName(localPlayerName);
        };

        Events::initRwEvent += [] {
            overlay_.Initialize();
            crosshairSwitcher_.Initialize();
            squareMap_.Initialize();
            hudSpriteManager_.Initialize();
            weaponIconManager_.Initialize();
            if (!nativeHudEditor_.Initialize()) {
                keybinder::Logger::Error("Interface hooks failed: %s", nativeHudEditor_.GetLastError().c_str());
            }
            if (!interfaceEditor_.Initialize()) {
                keybinder::Logger::Error("InterfaceEditor hooks failed to initialize; custom zone text may not work");
            }

            auto pngFiles = textureManager_.ScanDirectory("hitmarkers");
            auto crosshairFiles = textureManager_.ScanDirectory("crosshairs");
            if (auto* device = overlay_.GetDevice()) {
                quickMap_.OnDeviceReset(device);
                for (const auto& path : pngFiles) {
                    textureManager_.LoadTexture(path, device);
                }
                for (const auto& path : crosshairFiles) {
                    textureManager_.LoadTexture(path, device);
                }
            }
            crosshairSwitcher_.OnDeviceReset();
            squareMap_.OnDeviceReset();
            hudSpriteManager_.OnDeviceReset();
            weaponIconManager_.OnDeviceReset();
        };
        Events::drawHudEvent += [&]() {
            if (g_shutdown_phase.load() != 0) {
                return;
            }

            bridge_.Initialize();
            onlineDataManager_.SetWantedSession(CurrentWantedSession());
            bridge_.SetWantedRefreshEnabled(settingsManager_.Get().online_enabled
                && settingsManager_.Get().online_wanted_overlay_enabled);
            bridge_.Update();
            RefreshClaimsAccess();
            forumBrowser_.Update();
            sprays_.Update();
            sprayTour_.Update();
            claimsTour_.Update();
            gps_.Update();
            if (const auto* netGame = bridge_.GetNetGame(); netGame
                && netGame->m_nGameState == sampapi::v03dl::CNetGame::GAME_MODE_CONNECTED) {
                const auto* localPlayer = bridge_.GetLocalPlayer();
                if (localPlayer && localPlayer->m_bIsActive && !localPlayer->m_bIsWasted
                    && !localPlayer->m_bDoesSpectating && localPlayer->m_pPed) {
                    keybinder::NotifyReconnectGameEntered();
                }
            }
            speedometerManager_.Update();
            SyncOnlineRuntimeContext();
            inputManager_.Initialize();
            UpdateVoice();
            inputManager_.Update();
            interfaceEditor_.ApplyCurrentPreset();
            if (const auto* preset = interfaceEditor_.GetPreset(interfaceEditor_.GetActivePreset())) {
                nativeHudEditor_.SetLayout(preset->layout);
            }

            static bool overlayWasVisible = false;
            static bool quickMapWasVisible = false;
            static bool onlineQuickWasVisible = false;

            if (quickMap_.IsVisible() || settingsManager_.Get().quickmap_enabled) {
                quickMap_.Update();
            }

            onlineOverlayRenderer_.Update();
            const auto onlineUpdateTime = std::chrono::steady_clock::now();
            static auto previousOnlineUpdateTime = onlineUpdateTime;
            const float onlineDelta = std::chrono::duration<float>(onlineUpdateTime - previousOnlineUpdateTime).count();
            previousOnlineUpdateTime = onlineUpdateTime;
            std::vector<std::string> drugTimerLines;
            if (RefreshDrugTimerSession()) {
                for (const auto& drug : drugUseTracker_.TakeReadyDrugs(onlineUpdateTime)) {
                    // This notice belongs to the current session; do not leave
                    // a deferred chat message behind if the connection ends.
                    bridge_.SendLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Du kannst " + drug + " wieder konsumieren.");
                }
                for (const auto& timer : drugUseTracker_.Snapshot(onlineUpdateTime)) {
                    drugTimerLines.push_back(timer.displayName);
                    if (timer.cooldownDuration > 0) {
                        drugTimerLines.push_back("Cooldown: " + std::to_string(timer.cooldownSeconds) + " s");
                    }
                    if (timer.aftereffectDuration > 0) {
                        drugTimerLines.push_back("Abklingzeit: " + std::to_string(timer.aftereffectSeconds) + " s");
                    }
                }
            }
            onlineOverlayController_.SetDrugTimerLines(std::move(drugTimerLines));
            onlineOverlayController_.Update(onlineDelta);

            bool overlayVisible = overlay_.IsVisible();
            bool quickMapVisible = quickMap_.IsVisible();
            bool onlineQuickVisible = onlineOverlayRenderer_.IsVisible();

            // Mutual exclusivity: main overlay, QuickMap, and online quick overlay
            if (overlayVisible && !overlayWasVisible && (quickMapVisible || onlineQuickVisible)) {
                quickMap_.Hide();
                onlineOverlayRenderer_.Hide();
                quickMapVisible = false;
                onlineQuickVisible = false;
            } else if ((quickMapVisible && !quickMapWasVisible && overlayVisible) ||
                       (onlineQuickVisible && !onlineQuickWasVisible && overlayVisible)) {
                overlay_.Hide();
                overlayVisible = false;
            } else if (overlayVisible && (quickMapVisible || onlineQuickVisible)) {
                overlay_.Hide();
                overlayVisible = false;
            }

            // QuickMap and online quick overlay also mutually exclusive
            if (quickMapVisible && onlineQuickVisible) {
                onlineOverlayRenderer_.Hide();
                onlineQuickVisible = false;
            }

            overlayWasVisible = overlayVisible;
            quickMapWasVisible = quickMapVisible;
            onlineQuickWasVisible = onlineQuickVisible;

            if (quickMap_.IsVisible()) {
                quickMap_.SetRenderData(quickMap_.ExtractRenderData(&bridge_));
            }

            std::vector<keybinder::RssToastData> newItems = rssFeedManager_.ConsumeNewItems();
            for (const keybinder::RssToastData& item : newItems) {
                if (settingsManager_.Get().rss_notification_mode == keybinder::RssNotificationMode::Chat) {
                    bridge_.QueueLocalMessage(BuildRssChatNotification(item));
                } else {
                    toastNotification_.Enqueue(item.feedName, item.title, item.author);
                }
            }

            std::vector<keybinder::OnlinePlayerLookupResult> completedLookups = onlinePlayerInfoService_.ConsumeCompletedLookups();
            for (std::size_t i = 0; i < completedLookups.size(); ++i) {
                bridge_.SendLocalMessage(completedLookups[i].chatMessage);
            }
            toastNotification_.Update();
            
            static bool slashCommandsRegistered = false;
            if (!slashCommandsRegistered) {
                RegisterKeybindSlashCommands();
                slashCommandsRegistered = true;
            }
        };
        Events::drawFontsEvent += [&]() {
            if (g_shutdown_phase.load() != 0) {
                return;
            }

            // Draw the overlay after the HUD pass so the ImGui UI sits on top of
            // SA-MP chat and other late HUD elements instead of underneath them.
            overlay_.Render();

        };
        // Prepare the normal GTA checkpoint before the world effects pass.
        // HUD polling below is also retained for clients replacing this call.
        Events::renderSceneEvent += [&]() {
            if (g_shutdown_phase.load() == 0) { sprays_.Update(); sprayTour_.Update(); claimsTour_.Update(); gps_.Update(); }
        };
        Events::gameProcessEvent += [&]() {
            if (g_shutdown_phase.load() != 0) return;
            std::string reconnectError;
            if (keybinder::UpdateReconnect(reconnectError)) {
                bridge_.QueueLocalMessage("{FF6600}[NL-BINDER]{FFFFFF} " + reconnectError);
            }
            inputManager_.ApplyEarlySuppressedKeys();

            if (overlay_.OwnsMouseInput()) {
                // Suppress mouse-look before the game consumes per-frame input.
                // The later HUD/render passes are too late to reliably stop camera
                // movement, but we intentionally keep this suppression scoped to
                // mouse/camera state so player and vehicle momentum continue.
                keybinder::SuppressGameMouseInput();
            }
        };
        Events::d3dLostEvent += [] {
            forumBrowser_.OnDeviceLost();
            hudSpriteManager_.OnDeviceLost();
            weaponIconManager_.OnDeviceLost();
            squareMap_.OnDeviceLost();
            crosshairSwitcher_.OnDeviceLost();
            quickMap_.OnDeviceLost();
            overlay_.OnDeviceLost();
            textureManager_.ReleaseAll();
        };
        Events::d3dResetEvent += [] {
            overlay_.OnDeviceReset();

            textureManager_.ReloadAll(overlay_.GetDevice());
            quickMap_.OnDeviceReset(overlay_.GetDevice());
            crosshairSwitcher_.OnDeviceReset();
            squareMap_.OnDeviceReset();
            hudSpriteManager_.OnDeviceReset();
            weaponIconManager_.OnDeviceReset();
        };
        Events::shutdownRwEvent += [] {
            g_shutdown_phase.store(2);
            keybinder::NearbyWantedLabels::Shutdown();
            keybinder::Logger::Info("=== NLBinder shutdown initiated ===");

            // Export kill tracker data to unified config before saving.
            // JobTracker persistence is flushed by bridge_.Shutdown() into jobs_data.json.
            ExportKillTrackerStateToSettings();

            rssFeedManager_.Shutdown();
            onlinePlayerInfoService_.Shutdown();
            if (g_voice.engine) { g_voice.engine->Shutdown(); delete g_voice.engine; g_voice.engine = nullptr; }

            keybinder::Logger::Info("Phase 1: Saving %zu keybind(s) and settings to unified config", keybindManager_.Count());
            if (!keybindManager_.Save(&settingsManager_)) {
                keybinder::Logger::Error("Failed to save unified config on shutdown");
            }
            crosshairSwitcher_.Shutdown();
            squareMap_.Shutdown();
            hudSpriteManager_.Shutdown();
            weaponIconManager_.Shutdown();
            forumBrowser_.Shutdown();
            sprayTour_.Shutdown(); claimsTour_.Shutdown();
            sprays_.Shutdown();
            gps_.Shutdown(); keybinder::ClearGpsDestinationMarker();
            onlineOverlayRenderer_.Shutdown();
            quickMap_.Shutdown();
            speedometerManager_.Shutdown();
            textDrawAdapter_.Shutdown();
            nativeHudEditor_.Shutdown();
            interfaceEditor_.Shutdown();
            interfaceEditor_.RestoreOriginalValues();
            keybinder::Logger::Info("Phase 2: Shutting down SAMPBridge");
            hitsoundPlayer_.Shutdown();
            textureManager_.ReleaseAll();
            bridge_.Shutdown();
            keybinder::Logger::Info("Phase 3: Shutting down ImGuiOverlay");
            overlay_.Shutdown();
            keybinder::Logger::Info("Phase 4: Shutting down Logger");
            keybinder::Logger::Info("NLBinder shutdown complete");
            g_shutdown_phase.store(3);
            keybinder::Logger::Shutdown();
        };
    }
    
    ~Keybinder() {
        int phase = g_shutdown_phase.load();

        if (phase == 0) {
            rssFeedManager_.Shutdown();
            onlinePlayerInfoService_.Shutdown();
        }

        if (phase == 3) {
            OutputDebugStringA("[NLBinder] Clean shutdown already complete");
            return;
        }
        
        // Emergency exit (e.g., /q command) — do NOTHING except mark phase.
        // Unpatching hooks doesn't always work during teardown; instead just
        // mark phase so destructors know to skip all cleanup.
        OutputDebugStringA("[NLBinder] Emergency exit detected - skipping cleanup");
        
        g_shutdown_phase.store(1);
    }

private:
    static keybinder::ImGuiOverlay overlay_;
    static SAMPBridge bridge_;
    static keybinder::KeybindManager keybindManager_;
    static keybinder::ActionExecutor executor_;
    static keybinder::InputManager inputManager_;
    static keybinder::MainWindowUI mainWindowUI_;
    static keybinder::SettingsManager settingsManager_;
    static keybinder::RssFeedManager rssFeedManager_;
    static keybinder::OnlinePlayerInfoService onlinePlayerInfoService_;
    static keybinder::OnlineDataManager onlineDataManager_;
    static keybinder::ToastNotification toastNotification_;
    static keybinder::Hitmarker hitmarker_;
    static keybinder::HitmarkerRenderer hitmarkerRenderer_;
    static keybinder::HitsoundPlayer hitsoundPlayer_;
    static keybinder::CrosshairSwitcher crosshairSwitcher_;
    static keybinder::SquareMap squareMap_;
    static keybinder::HudSpriteManager hudSpriteManager_;
    static keybinder::WeaponIconManager weaponIconManager_;
    static keybinder::InterfaceEditor interfaceEditor_;
    static keybinder::NativeHudEditor nativeHudEditor_;
    static keybinder::TextureManager textureManager_;
    static keybinder::QuickMap quickMap_;
    static keybinder::OnlineOverlayRenderer onlineOverlayRenderer_;
    static keybinder::OnlineEventDetector onlineEventDetector_;
    static keybinder::OnlineOverlayController onlineOverlayController_;
    static keybinder::DrugUseTracker drugUseTracker_;
    static std::string drugTimerPlayerName_;
    static bool RefreshDrugTimerSession();
    static std::string ResolveCurrentLocalFaction();
    static void RefreshClaimsAccess(bool force = false);
    static std::string CurrentSpraysSession();
    static std::string CurrentTourIdentity();
    static std::string CurrentWantedSession();
    static std::string CurrentFactionTourSession(keybinder::FactionRole role);
    static void UpdateVoice();
    static void RenderVoice();
    static bool VoiceInputAvailable();
    static bool VoiceModifiersDown();
    static bool EnsureVoiceEngine();
    static const std::vector<keybinder::GpsEntry>& ClaimsTourPoints();
    static std::string claimsSessionIdentity_;
    static std::chrono::steady_clock::time_point nextClaimsAccessRefresh_;
    static keybinder::TextDrawAdapter textDrawAdapter_;
    static keybinder::GpsManager gps_;
    static keybinder::SpraysNavigator sprays_;
    static keybinder::WaypointTour sprayTour_, claimsTour_;
    static keybinder::ForumBrowser forumBrowser_;
    static keybinder::SpeedometerManager speedometerManager_;
    static keybinder::SpeedometerUI speedometerUI_;
};

keybinder::ImGuiOverlay Keybinder::overlay_{};
SAMPBridge Keybinder::bridge_{};
keybinder::KeybindManager Keybinder::keybindManager_{};
keybinder::ActionExecutor Keybinder::executor_{};
keybinder::InputManager Keybinder::inputManager_{};
keybinder::MainWindowUI Keybinder::mainWindowUI_{};
keybinder::SettingsManager Keybinder::settingsManager_{};
keybinder::RssFeedManager Keybinder::rssFeedManager_{Keybinder::settingsManager_};
keybinder::OnlinePlayerInfoService Keybinder::onlinePlayerInfoService_{};
keybinder::OnlineDataManager Keybinder::onlineDataManager_{};
keybinder::ToastNotification Keybinder::toastNotification_{};
keybinder::Hitmarker Keybinder::hitmarker_{};
keybinder::HitmarkerRenderer Keybinder::hitmarkerRenderer_{};
keybinder::HitsoundPlayer Keybinder::hitsoundPlayer_{};
keybinder::CrosshairSwitcher Keybinder::crosshairSwitcher_{};
keybinder::SquareMap Keybinder::squareMap_{};
keybinder::HudSpriteManager Keybinder::hudSpriteManager_{};
keybinder::WeaponIconManager Keybinder::weaponIconManager_{};
keybinder::InterfaceEditor Keybinder::interfaceEditor_{};
keybinder::NativeHudEditor Keybinder::nativeHudEditor_{};
keybinder::TextureManager Keybinder::textureManager_{};
keybinder::QuickMap Keybinder::quickMap_{};
keybinder::OnlineOverlayRenderer Keybinder::onlineOverlayRenderer_{};
keybinder::OnlineEventDetector Keybinder::onlineEventDetector_{};
keybinder::OnlineOverlayController Keybinder::onlineOverlayController_{};
keybinder::DrugUseTracker Keybinder::drugUseTracker_{};
std::string Keybinder::drugTimerPlayerName_{};
std::string Keybinder::claimsSessionIdentity_{};
std::chrono::steady_clock::time_point Keybinder::nextClaimsAccessRefresh_{};
keybinder::TextDrawAdapter Keybinder::textDrawAdapter_{};
keybinder::GpsManager Keybinder::gps_{};
keybinder::SpraysNavigator Keybinder::sprays_{};
keybinder::WaypointTour Keybinder::sprayTour_{};
keybinder::WaypointTour Keybinder::claimsTour_{};
keybinder::ForumBrowser Keybinder::forumBrowser_{};
keybinder::SpeedometerManager Keybinder::speedometerManager_{};
keybinder::SpeedometerUI Keybinder::speedometerUI_{};
Keybinder plugin_instance{};

bool Keybinder::EnsureVoiceEngine() {
    if (g_voice.engine) return true;
    try { g_voice.engine = new keybinder::VoiceEngine(); }
    catch (...) {
        g_voice.status = "Sprachdienst konnte nicht gestartet werden.";
        g_voice.visibleUntil = GetTickCount64() + 4000;
        bridge_.SendLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} " + g_voice.status);
        return false;
    }
    return true;
}

bool Keybinder::VoiceModifiersDown() {
    const auto& s = settingsManager_.Get();
    const auto down = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    return down(VK_MENU) == s.voice_ptt_alt && down(VK_CONTROL) == s.voice_ptt_ctrl
        && down(VK_SHIFT) == s.voice_ptt_shift;
}

bool Keybinder::VoiceInputAvailable() {
    const auto& settings = settingsManager_.Get();
    if (settings.voice_ptt_key == settings.ui_toggle_hotkey || settings.voice_ptt_key == settings.quickmap_hotkey) return false;
    if (CurrentTourIdentity().empty() || g_voice.afk.load(std::memory_order_acquire)
        || bridge_.IsChatOpen() || bridge_.IsDialogOpen() || bridge_.IsCursorActive()
        || overlay_.IsVisible() || quickMap_.IsVisible() || forumBrowser_.IsOpen()
        || gps_.IsListOpen() || sprays_.IsOpen() || mainWindowUI_.IsVoiceMoveModeActive()
        || onlineOverlayRenderer_.IsPersistentOverlayMoveModeActive() || interfaceEditor_.IsElementMoveModeActive()) return false;
    auto* device = overlay_.GetDevice();
    D3DDEVICE_CREATION_PARAMETERS parameters{};
    if (!device || FAILED(device->GetCreationParameters(&parameters)) || !parameters.hFocusWindow) return false;
    return GetForegroundWindow() == parameters.hFocusWindow && !IsIconic(parameters.hFocusWindow);
}

void Keybinder::UpdateVoice() {
    const auto& settings = settingsManager_.Get();
    const auto identity = CurrentTourIdentity();
    if (identity != g_voice.knownSession) {
        if (g_voice.engine) g_voice.engine->CancelListening();
        g_voice.afk.store(false, std::memory_order_release);
        g_voice.onDuty.store(false, std::memory_order_release);
        g_voice.pressed = g_voice.waiting = false;
        g_voice.pttArmed = false;
        g_voice.micTest = g_voice.micHeld = false;
        g_voice.generation = 0;
        g_voice.knownSession = identity;
    }
    const bool available = settings.voice_enabled && VoiceInputAvailable();
    const auto factionRole = keybinder::ClassifyFaction(bridge_.GetLocalFaction());
    const bool police = !identity.empty() && factionRole == keybinder::FactionRole::Police;
    const bool dispatchAllowed = police && settings.voice_enabled && settings.voice_dispatch_enabled
        && (!settings.voice_dispatch_duty_only || g_voice.onDuty.load(std::memory_order_acquire));
    if (!identity.empty() && factionRole != keybinder::FactionRole::Unknown
        && factionRole != keybinder::FactionRole::Police && settings.voice_dispatch_enabled) {
        settingsManager_.GetMutable().voice_dispatch_enabled = false;
        keybindManager_.Save(&settingsManager_);
    }
    if (!dispatchAllowed && bridge_.GetVoiceDispatchFlow().IsActive()) bridge_.CancelVoiceDispatch();
    if (bridge_.GetVoiceDispatchFlow().GetStage() == keybinder::VoiceDispatchFlow::Stage::AwaitConfirmation) {
        const int confirmKey = settings.voice_dispatch_confirm_key;
        if (available && confirmKey > 0 && confirmKey < 256 && !(GetAsyncKeyState(confirmKey) & 0x8000))
            g_voice.confirmLatch.Observe(true, false);
        else if (!available) g_voice.confirmLatch.Observe(false, true);
    } else g_voice.confirmLatch.Reset();
    if (g_voice.cancelRequested) {
        bridge_.CancelVoiceDispatch();
        g_voice.status = "Vorgang abgebrochen."; g_voice.visibleUntil = GetTickCount64() + 3000;
        if (g_voice.engine && settings.voice_dispatch_tts_enabled) g_voice.engine->Speak(g_voice.status, settings.voice_dispatch_volume, settings.voice_speaker_id, settings.voice_dispatch_radio_filter);
        g_voice.cancelRequested = false;
    }
    if (g_voice.confirmRequested) {
        if (dispatchAllowed && available && bridge_.ConfirmVoiceDispatch()) {
            g_voice.status = "Bestätigung erhalten.";
            if (g_voice.engine && settings.voice_dispatch_sounds_enabled) g_voice.engine->PlaySignal(keybinder::VoiceSignal::Confirm, settings.voice_dispatch_volume);
            if (g_voice.engine && settings.voice_dispatch_tts_enabled) g_voice.engine->Speak("Vorgang bestätigt.", settings.voice_dispatch_volume, settings.voice_speaker_id, settings.voice_dispatch_radio_filter);
        }
        g_voice.confirmRequested = false;
    }
    if (g_voice.micTest && !overlay_.IsVisible()) {
        g_voice.micHeld = false;
        mainWindowUI_.StopVoiceMicTest();
        if (g_voice.engine) g_voice.engine->CancelListening();
        g_voice.micHeld = g_voice.micTest = g_voice.waiting = false;
        g_voice.generation = 0;
    }
    const int key = settings.voice_ptt_key;
    const bool triggerDown = key > 0 && key < 256 && (GetAsyncKeyState(key) & 0x8000);
    const bool held = triggerDown && VoiceModifiersDown();
    if (!available) g_voice.pttArmed = false;
    else if (!triggerDown) g_voice.pttArmed = true;
    const auto now = GetTickCount64();
    if (!available && !g_voice.micTest && (g_voice.pressed || g_voice.waiting)) {
        if (g_voice.engine) g_voice.engine->CancelListening();
        g_voice.pressed = g_voice.waiting = false;
        g_voice.generation = 0;
        g_voice.status = "Vorgang abgebrochen.";
        g_voice.visibleUntil = now + 2500;
    }
    if (available && held && g_voice.pttArmed && !g_voice.pressed && !g_voice.waiting
        && !bridge_.GetVoiceDispatchFlow().IsActive()) {
        g_voice.pttArmed = false;
        std::vector<std::string> phrases;
        for (const auto& bind : keybindManager_.GetAll()) {
            if (!bind.enabled || !bind.voiceEnabled || bind.actions.empty()) continue;
            phrases.push_back(bind.name);
            phrases.insert(phrases.end(), bind.voiceAliases.begin(), bind.voiceAliases.end());
        }
        g_voice.pressed = true;
        g_voice.session = identity;
        g_voice.dispatchTargets.clear(); g_voice.dispatchOffences.clear();
        if (dispatchAllowed) {
            for (const auto& player : bridge_.GetVoiceDispatchPlayers()) {
                g_voice.dispatchTargets.push_back(player.second);
                g_voice.dispatchTargets.push_back(std::to_string(player.first));
            }
            for (const char* offence : keybinder::kVoiceWantedOffences) g_voice.dispatchOffences.emplace_back(offence);
        }
        g_voice.recognized.clear(); g_voice.bind.clear(); g_voice.level = 0.0f;
        g_voice.recognizedConfidence = -2; g_voice.recognizedProposal = false;
        g_voice.visibleUntil = now + 3000;
        if (phrases.empty() && (g_voice.dispatchTargets.empty() || g_voice.dispatchOffences.empty())) {
            g_voice.status = "Keine Sprachbefehle freigegeben.";
        } else {
            if (EnsureVoiceEngine()) {
                if (settings.voice_sounds_enabled || (dispatchAllowed && settings.voice_dispatch_sounds_enabled))
                    g_voice.engine->PlaySignal(keybinder::VoiceSignal::Begin,
                        dispatchAllowed ? settings.voice_dispatch_volume : settings.voice_tts_volume);
                g_voice.generation = g_voice.engine->StartListening(phrases, settings.voice_mic_id,
                    g_voice.dispatchTargets, g_voice.dispatchOffences);
                g_voice.status = "Mikrofon wird vorbereitet – bitte warten ...";
            }
        }
    } else if (g_voice.pressed && (!held || !available)) {
        g_voice.pressed = false;
        if (available && g_voice.engine && g_voice.generation) {
            g_voice.engine->StopListening();
            g_voice.waiting = true;
            g_voice.status = "Verarbeite Sprachbefehl ...";
            g_voice.visibleUntil = now + 5000;
        }
    }
    if (g_voice.waiting && now >= g_voice.visibleUntil) {
        g_voice.engine->CancelListening();
        g_voice.waiting = false; g_voice.generation = 0;
        g_voice.micTest = false;
        g_voice.status = "Sprachbefehl nicht erkannt.";
        g_voice.visibleUntil = now + 2500;
    }
    if (g_voice.engine) {
        keybinder::VoiceEvent event;
        while (g_voice.engine->PollEvent(event)) {
            if (event.type == keybinder::VoiceEvent::Type::Devices) {
                std::vector<std::pair<std::string, std::string>> microphones, voices;
                for (const auto& item : event.microphones) microphones.emplace_back(item.id, item.name);
                for (const auto& item : event.voices) voices.emplace_back(item.id, item.name);
                mainWindowUI_.SetVoiceDevices(microphones, voices);
                continue;
            }
            if (event.type == keybinder::VoiceEvent::Type::Error && event.generation == 0) {
                g_voice.status = event.text; g_voice.visibleUntil = now + 4000;
                continue;
            }
            if (!g_voice.generation || event.generation != g_voice.generation) continue;
            if (event.type == keybinder::VoiceEvent::Type::Level) { g_voice.level = event.level; continue; }
            if (event.type == keybinder::VoiceEvent::Type::Interference) {
                if (g_voice.pressed && !event.text.empty()) g_voice.status = "Audiohinweis: " + event.text;
                continue; // A hint is never a recognition result.
            }
            if (event.type == keybinder::VoiceEvent::Type::Listening) { g_voice.status = "Mikrofon bereit – jetzt sprechen."; continue; }
            if (event.type == keybinder::VoiceEvent::Type::PhraseReady) {
                if (g_voice.pressed) g_voice.status = event.confidence >= settings.voice_confidence
                    ? "Erkannt – Taste loslassen."
                    : "Sicherheit zu niedrig – Taste loslassen.";
                continue;
            }
            if (event.type == keybinder::VoiceEvent::Type::Error) {
                g_voice.micHeld = false;
                mainWindowUI_.StopVoiceMicTest();
                g_voice.micTest = false;
                g_voice.status = event.text; g_voice.waiting = false; g_voice.generation = 0;
                g_voice.visibleUntil = now + 4000;
                bridge_.SendLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} " + event.text);
                continue;
            }
            if (!g_voice.waiting) continue;
            g_voice.waiting = false; g_voice.generation = 0; g_voice.level = 0.0f;
            if (!g_voice.micTest && (settings.voice_sounds_enabled || (dispatchAllowed && settings.voice_dispatch_sounds_enabled)))
                g_voice.engine->PlaySignal(keybinder::VoiceSignal::End,
                    dispatchAllowed ? settings.voice_dispatch_volume : settings.voice_tts_volume);
            g_voice.recognized = event.text;
            g_voice.recognizedConfidence = event.confidence;
            g_voice.recognizedProposal = event.type != keybinder::VoiceEvent::Type::Recognized
                || event.confidence < settings.voice_confidence;
            if (g_voice.micTest) {
                g_voice.micTest = false;
                g_voice.status = event.type == keybinder::VoiceEvent::Type::Recognized
                    ? "Mikrofontest: Sprache erkannt." : "Mikrofontest beendet.";
                g_voice.visibleUntil = now + 2500;
                continue;
            }
            const auto* bind = event.type == keybinder::VoiceEvent::Type::Recognized
                && event.confidence >= settings.voice_confidence && available && identity == g_voice.session
                ? keybindManager_.FindUniqueVoiceBind(event.text) : nullptr;
            int dispatchMatches = 0;
            bool bindAccepted = false;
            std::string target, offence;
            if (event.type == keybinder::VoiceEvent::Type::Recognized && event.confidence >= settings.voice_confidence
                && available && identity == g_voice.session && dispatchAllowed
                && event.text.size() > 7 && EqualVoiceText(event.text.substr(0, 6), "Wanted") && event.text[6] == ' ') {
                const std::string remainder = event.text.substr(7);
                for (const auto& candidate : g_voice.dispatchOffences) {
                    if (remainder.size() <= candidate.size() || remainder[remainder.size() - candidate.size() - 1] != ' ') continue;
                    if (!EqualVoiceText(remainder.substr(remainder.size() - candidate.size()), candidate)) continue;
                    const std::string possibleTarget = remainder.substr(0, remainder.size() - candidate.size() - 1);
                    for (const auto& item : g_voice.dispatchTargets) {
                        if (!EqualVoiceText(possibleTarget, item)) continue;
                        ++dispatchMatches; target = item; offence = candidate;
                    }
                }
            }
            const bool wantedPhrase = event.text.size() > 7 && EqualVoiceText(event.text.substr(0, 6), "Wanted") && event.text[6] == ' ';
            if (event.type != keybinder::VoiceEvent::Type::Recognized)
                g_voice.status = event.ambiguous ? "Mehrere Sprachbefehle erkannt. Bitte nur einen sprechen."
                    : "Sprachbefehl nicht erkannt. Bitte erneut versuchen.";
            else if (event.confidence < settings.voice_confidence)
                g_voice.status = "Windows ist bei diesem Vorschlag unsicher. Bitte erneut sprechen.";
            else if (!available || identity != g_voice.session)
                g_voice.status = "Sprachbefehl abgebrochen: Spielstatus hat sich geändert.";
            else if (bind && dispatchMatches) g_voice.status = "Sprachbefehl ist mehrdeutig.";
            else if (dispatchMatches == 1) {
                std::string error;
                if (settings.voice_test_mode) g_voice.status = "Test erkannt; keine Wanted-Vergabe vorbereitet.";
                else if (bridge_.RequestVoiceDispatch(event.text, target, offence, true,
                        static_cast<unsigned long>(settings.voice_dispatch_timeout_seconds) * 1000, error)) {
                    g_voice.confirmLatch.Reset();
                    g_voice.status = "Warte auf Bestätigung ...";
                    g_voice.bind = "SAPD Voice Dispatch";
                    bridge_.SendLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Sprachbefehl erkannt. Warte auf Bestätigung.");
                    bridge_.SendLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} Drücke " + VoiceKeyName(settings.voice_dispatch_confirm_key) + ", um die Wanted-Vergabe zu bestätigen.");
                    if (settings.voice_dispatch_tts_enabled) g_voice.engine->Speak("Warte auf Bestätigung.", settings.voice_dispatch_volume, settings.voice_speaker_id, settings.voice_dispatch_radio_filter);
                } else g_voice.status = error;
            }
            else if (dispatchMatches > 1) g_voice.status = "Spieler oder Tatbestand ist nicht eindeutig.";
            else if (!bind && wantedPhrase && !dispatchAllowed) g_voice.status = "SAPD-Funk ist nicht verfügbar oder nicht aktiviert.";
            else if (!bind && wantedPhrase) g_voice.status = "Spieler oder Tatbestand nicht gefunden. Bitte erneut sprechen.";
            else if (!bind) g_voice.status = "Kein eindeutig freigegebener Bind für diesen Sprachbefehl.";
            else if (!keybinder::AreVoiceActionsAllowed(bind->actions))
                g_voice.status = "Dieser Bind enthält Aktionen, die per Sprache nicht unterstützt werden.";
            else if (executor_.IsExecuting()) g_voice.status = "Ein anderer Bind läuft bereits.";
            else {
                g_voice.bind = bind->name;
                bindAccepted = true;
                if (settings.voice_test_mode) g_voice.status = "Test erkannt; keine Aktion ausgeführt.";
                else { executor_.Execute(bind->actions); g_voice.status = "Sprachbefehl ausgeführt."; }
            }
            if (g_voice.bind.empty() && !g_voice.status.empty())
                bridge_.SendLocalMessage("{33CCFF}[NL-BINDER]{FFFFFF} " + g_voice.status);
            g_voice.visibleUntil = now + 3500;
            if (settings.voice_history_enabled) {
                std::time_t stamp = std::time(nullptr); std::tm local{}; localtime_s(&local, &stamp);
                char time[16]{}; std::strftime(time, sizeof(time), "%H:%M:%S", &local);
                mainWindowUI_.AddVoiceHistory(std::string(time) + " | " + g_voice.recognized + " | " + g_voice.bind
                    + " | Sicherheit " + std::to_string(event.confidence) + " | " + g_voice.status);
            }
            if (settings.voice_tts_enabled && dispatchMatches == 0) g_voice.engine->Speak(g_voice.status, settings.voice_tts_volume, settings.voice_speaker_id);
            if (dispatchMatches == 0 && settings.voice_sounds_enabled)
                g_voice.engine->PlaySignal(bindAccepted ? keybinder::VoiceSignal::Confirm : keybinder::VoiceSignal::Error, settings.voice_tts_volume);
        }
    }
    mainWindowUI_.SetVoiceStatus(g_voice.status, g_voice.recognized, g_voice.bind, g_voice.level);
}

void Keybinder::RenderVoice() {
    auto& settings = settingsManager_.GetMutable();
    const bool moving = mainWindowUI_.IsVoiceMoveModeActive();
    const auto& dispatch = bridge_.GetVoiceDispatchFlow();
    const bool pending = dispatch.IsActive() && keybinder::IsPoliceMember(bridge_.GetLocalFaction());
    if (!moving && (!settings.voice_overlay_enabled || (!g_voice.pressed && !g_voice.waiting && !pending && GetTickCount64() >= g_voice.visibleUntil))) return;
    const auto* viewport = ImGui::GetMainViewport();
    if (!viewport) return;
    const float scale = (std::clamp)(settings.voice_overlay_scale, 0.5f, 2.0f);
    const float width = 300.0f * scale;
    ImVec2 position(settings.voice_overlay_x < 0 ? viewport->Pos.x + viewport->Size.x - width - 18.0f : settings.voice_overlay_x,
        settings.voice_overlay_y < 0 ? viewport->Pos.y + 160.0f : settings.voice_overlay_y);
    ImGui::SetNextWindowPos(position, moving ? ImGuiCond_Appearing : ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(width, 0));
    ImGui::SetNextWindowBgAlpha(0.85f);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize
        | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing;
    if (!moving) flags |= ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoInputs;
    if (ImGui::Begin("##VoiceOverlay", nullptr, flags)) {
        ImGui::SetWindowFontScale(scale);
        const auto icon = ImGui::GetCursorScreenPos();
        auto* iconDraw = ImGui::GetWindowDrawList();
        const ImU32 iconColor = IM_COL32(51, 204, 255, 255);
        iconDraw->AddRectFilled(ImVec2(icon.x + 5.0f * scale, icon.y + 1.0f * scale),
            ImVec2(icon.x + 11.0f * scale, icon.y + 12.0f * scale), iconColor, 3.0f * scale);
        iconDraw->AddLine(ImVec2(icon.x + 8.0f * scale, icon.y + 12.0f * scale),
            ImVec2(icon.x + 8.0f * scale, icon.y + 16.0f * scale), iconColor, 1.5f * scale);
        iconDraw->AddLine(ImVec2(icon.x + 4.0f * scale, icon.y + 16.0f * scale),
            ImVec2(icon.x + 12.0f * scale, icon.y + 16.0f * scale), iconColor, 1.5f * scale);
        ImGui::Dummy(ImVec2(18.0f * scale, 18.0f * scale));
        ImGui::SameLine();
        ImGui::TextUnformatted(pending ? "SAPD Voice Dispatch" : "Sprachsteuerung");
        ImGui::Separator();
        ImGui::TextWrapped("%s", moving ? "Verschieben; ESC speichert." : g_voice.status.c_str());
        const ImVec2 waveStart = ImGui::GetCursorScreenPos();
        const float waveWidth = ImGui::GetContentRegionAvail().x;
        const float waveHeight = 24.0f * scale;
        auto* waveDraw = ImGui::GetWindowDrawList();
        const float level = (std::clamp)(g_voice.level, 0.0f, 1.0f);
        constexpr int bars = 24;
        for (int i = 0; i < bars; ++i) {
            const float envelope = 0.35f + 0.65f * std::abs(std::sin(static_cast<float>(ImGui::GetTime()) * 4.0f + i * 0.65f));
            const float height = (2.0f + level * (waveHeight - 2.0f) * envelope);
            const float x = waveStart.x + i * waveWidth / bars;
            waveDraw->AddRectFilled(ImVec2(x, waveStart.y + (waveHeight - height) * 0.5f),
                ImVec2(x + (std::max)(1.0f, waveWidth / bars - 3.0f), waveStart.y + (waveHeight + height) * 0.5f),
                IM_COL32(51, 204, 255, 230), 2.0f);
        }
        ImGui::Dummy(ImVec2(waveWidth, waveHeight));
        if (!g_voice.recognized.empty()) {
            ImGui::TextWrapped(g_voice.recognizedProposal ? "Vorschlag: %s" : "Erkannt: %s", g_voice.recognized.c_str());
            if (g_voice.recognizedConfidence >= -1 && g_voice.recognizedConfidence <= 1) {
                const char* confidence = g_voice.recognizedConfidence < 0 ? "Niedrig" :
                    (g_voice.recognizedConfidence == 0 ? "Normal" : "Hoch");
                ImGui::Text("Sicherheit: %s", confidence);
            }
        }
        if (!g_voice.bind.empty()) ImGui::TextWrapped("Bind: %s", g_voice.bind.c_str());
        if (pending) {
            ImGui::TextWrapped("Spieler: %s (%d)", dispatch.PlayerName().c_str(), dispatch.PlayerId());
            ImGui::TextWrapped("Tatbestand: %s", dispatch.Offence().c_str());
            if (dispatch.GetStage() == keybinder::VoiceDispatchFlow::Stage::AwaitConfirmation) {
                ImGui::TextWrapped("Warte auf Bestätigung: %s", VoiceKeyName(settings.voice_dispatch_confirm_key).c_str());
                ImGui::Text("Verbleibend: %u s", (dispatch.RemainingMs(GetTickCount()) + 999u) / 1000u);
            } else ImGui::TextUnformatted("Serverdialog wird geprüft ...");
        }
        if (moving) { const auto p = ImGui::GetWindowPos(); settings.voice_overlay_x = p.x; settings.voice_overlay_y = p.y; }
    }
    ImGui::End();
}

std::string Keybinder::ResolveCurrentLocalFaction() {
    if (g_shutdown_phase.load() != 0) return {};
    const auto* network = bridge_.GetNetGame();
    const std::string playerName = bridge_.GetLocalPlayerName();
    if (!network || network->m_nGameState != sampapi::v03dl::CNetGame::GAME_MODE_CONNECTED || playerName.empty()) return {};
    const std::string ownFaction = bridge_.GetSynchronizedFaction();
    if (keybinder::ClassifyFaction(ownFaction) == keybinder::FactionRole::Unknown) return {};
    std::optional<std::string> liveFaction;
    if (const auto affiliation = onlineDataManager_.GetLiveAffiliationFor(playerName)) {
        // A gang with a faction-like name does not grant faction membership.
        liveFaction = affiliation->isFaction ? affiliation->name : "Zivilist";
    }
    return keybinder::ReconcileLocalFaction(ownFaction, liveFaction);
}

std::string Keybinder::CurrentWantedSession() {
    if (g_shutdown_phase.load() != 0) return {};
    const auto* network = bridge_.GetNetGame();
    const auto name = bridge_.GetLocalPlayerName();
    if (!network || network->m_nGameState != sampapi::v03dl::CNetGame::GAME_MODE_CONNECTED || name.empty()) return {};
    return std::string(network->m_szHostAddress, strnlen(network->m_szHostAddress, 257))
        + ":" + std::to_string(network->m_nPort) + "/"
        + keybinder::OnlineOverlayController::NormalizeMarkerName(name);
}

std::string Keybinder::CurrentTourIdentity() {
    if (g_shutdown_phase.load() != 0) return {};
    const auto* network = bridge_.GetNetGame();
    const auto* player = bridge_.GetLocalPlayer();
    const std::string name = bridge_.GetLocalPlayerName();
    if (!network || network->m_nGameState != sampapi::v03dl::CNetGame::GAME_MODE_CONNECTED
        || name.empty() || !player || !player->m_bIsActive || player->m_bIsWasted
        || player->m_bDoesSpectating) return {};
    return std::string(network->m_szHostAddress, strnlen(network->m_szHostAddress, 257))
        + ":" + std::to_string(network->m_nPort) + "/"
        + keybinder::OnlineOverlayController::NormalizeMarkerName(name);
}

std::string Keybinder::CurrentFactionTourSession(keybinder::FactionRole role) {
    const auto identity = CurrentTourIdentity();
    return !identity.empty() && keybinder::ClassifyFaction(bridge_.GetLocalFaction()) == role
        ? identity : std::string{};
}

std::string Keybinder::CurrentSpraysSession() {
    const auto identity = CurrentTourIdentity();
    if (identity.empty()) return {};
    std::optional<std::string> liveAffiliation;
    if (const auto live = onlineDataManager_.GetLiveAffiliationFor(bridge_.GetLocalPlayerName()))
        liveAffiliation = live->name;
    return keybinder::CanUseSprayTags(bridge_.GetSynchronizedFaction(), liveAffiliation)
        ? identity : std::string{};
}

const std::vector<keybinder::GpsEntry>& Keybinder::ClaimsTourPoints() {
    static const auto points = []() {
        std::vector<keybinder::GpsEntry> result;
        result.reserve(keybinder::kRcbClaimSpots.size());
        for (const auto& point : keybinder::kRcbClaimSpots)
            result.push_back({static_cast<unsigned int>(result.size() + 1), std::string("Flagge ") + point.name,
                {point.x, point.y, point.z, 0}});
        return result;
    }();
    return points;
}

void Keybinder::RefreshClaimsAccess(bool force) {
    const auto* network = bridge_.GetNetGame();
    const std::string playerName = bridge_.GetLocalPlayerName();
    if (!network || network->m_nGameState != sampapi::v03dl::CNetGame::GAME_MODE_CONNECTED || playerName.empty()) {
        quickMap_.SetClaimsAllowed(false);
        claimsSessionIdentity_.clear();
        return;
    }
    const std::string identity = std::string(network->m_szHostAddress, strnlen(network->m_szHostAddress, 257))
        + ":" + std::to_string(network->m_nPort) + "/"
        + keybinder::OnlineOverlayController::NormalizeMarkerName(playerName);
    if (identity != claimsSessionIdentity_) {
        quickMap_.SetClaimsAllowed(false);
        claimsSessionIdentity_ = identity;
        nextClaimsAccessRefresh_ = {};
    }
    if (!force && !quickMap_.AreClaimsVisible()) return;
    const auto now = std::chrono::steady_clock::now();
    if (!force && now < nextClaimsAccessRefresh_) return;
    quickMap_.SetClaimsAllowed(keybinder::IsRcbMember(bridge_.GetLocalFaction()));
    nextClaimsAccessRefresh_ = now + std::chrono::milliseconds(250);
}

bool Keybinder::RefreshDrugTimerSession() {
    const auto& settings = settingsManager_.Get();
    const auto* netGame = bridge_.GetNetGame();
    const bool enabled = settings.online_enabled && settings.online_drug_timers_overlay_enabled;
    const std::string playerName = enabled && netGame
        && netGame->m_nGameState == sampapi::v03dl::CNetGame::GAME_MODE_CONNECTED
        ? bridge_.GetLocalPlayerName() : std::string{};
    // Do not carry another account's deadlines or completion messages through
    // a disconnect, account switch, or disabling this feature.
    if (playerName.empty() || playerName != drugTimerPlayerName_) {
        drugUseTracker_.Reset();
        drugTimerPlayerName_ = playerName;
    }
    return !playerName.empty();
}

// Definition of DoEmergencyShutdown - must be after Keybinder class definition
// so EmergencyShutdown() can access the static members.
static void DoEmergencyShutdown() {
    Keybinder::EmergencyShutdown();
}

// DllMain CRT sequence on DLL_PROCESS_DETACH:
//   1. _DllMainCRTStartup receives DLL_PROCESS_DETACH
//   2. Calls DllMain(DLL_PROCESS_DETACH) — THIS FUNCTION
//   3. Runs _cexit() -> atexit handlers -> static destructors
// We set g_shutdown_phase here so destructors know to skip cleanup.
BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpReserved) {
    if (fdwReason == DLL_PROCESS_DETACH) {
        // lpReserved != NULL means process is terminating (ExitProcess/TerminateProcess)
        // lpReserved == NULL means DLL is being unloaded via FreeLibrary
        const bool process_terminating = (lpReserved != nullptr);
        
        char buf[256];
        wsprintfA(buf, "DllMain DLL_PROCESS_DETACH: process_terminating=%d g_shutdown_phase=%d tid=%lu",
            process_terminating ? 1 : 0,
            g_shutdown_phase.load(),
            GetCurrentThreadId());
        OutputDebugStringA(buf);
        
        if (g_shutdown_phase.load() == 0) {
            // shutdownRwEvent never fired - mark emergency exit so destructors
            // know to skip all cleanup (no hook removal, no CRT usage).
            g_shutdown_phase.store(1);
        }
        
        if (process_terminating) {
            // Process is dying. Static destructors are about to run but CRT
            // may be partially torn down. The destructors already check
            // g_shutdown_phase and skip cleanup when != 2/3.
        }
    }
    else if (fdwReason == DLL_PROCESS_ATTACH) {
        OutputDebugStringA("[NLBinder] DLL_PROCESS_ATTACH");
    }
    return TRUE;
}
