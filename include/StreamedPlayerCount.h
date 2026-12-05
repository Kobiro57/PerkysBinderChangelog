#pragma once

namespace keybinder {

// The SA-MP player-info record carries the server's native NPC flag.
// Keep this independent from names: ordinary players can choose any name.
template <typename PlayerInfo>
bool IsStreamedHumanPlayer(const PlayerInfo* info) {
    if (info == nullptr || info->m_bIsNPC) return false;
    const auto* remote = info->m_pPlayer;
    return remote != nullptr && remote->m_pPed != nullptr && remote->m_pPed->m_pGamePed != nullptr;
}

} // namespace keybinder
