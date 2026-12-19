#pragma once

#include <chrono>
#include <cstddef>

namespace ng::server::cfg
{
    constexpr int MaxPlayers = 4;
    constexpr int MaxSlots = 5; // 4 joueurs + 1 slot temporaire (reconnexion)
    constexpr std::size_t MaxNameLen = 16;
    constexpr std::size_t MaxBufferSize = 4096;
    constexpr int PollTimeoutMs = 1000;
    constexpr int ListenBacklog = 8;
    constexpr std::chrono::seconds ReconnectDelay{60};
    // Fichier de sauvegarde : voir ng::savePath() (core/SavePath.h).
}