#include "Game.h"
#include "Game_Internal.h"
#include "Rules.h"
#include "SavePath.h"
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <stdexcept>

namespace
{
    constexpr int kOldestSaveVersion = 1;
    constexpr int kPlayerCountSaveVersion = 2;
    constexpr int kPlayerNamesSaveVersion = 3;
    constexpr int kCurrentSaveVersion = 3;
}

namespace ng
{

    bool Game::saveToFile(const std::string &path, int mode, const std::vector<std::string> &playerNames) const
    {
        // Binaire : fins de ligne LF identiques sur toutes les plateformes.
        std::ofstream f(toFsPath(path), std::ios::binary);
        if (!f)
            return false;
        f << "NERVOUS_SAVE " << kCurrentSaveVersion << '\n';
        f << "mode " << mode << "\n";
        f << "size " << board_.width() << " " << board_.height() << "\n";
        f << "players " << playerCount_ << "\n";
        f << "names";
        for (int i = 0; i < kMaxPlayers; ++i)
            f << ' ' << std::quoted(i < static_cast<int>(playerNames.size()) ? playerNames[static_cast<size_t>(i)] : std::string{});
        f << "\n";
        f << "phase " << static_cast<int>(phase_) << "\n";
        f << "current " << static_cast<int>(current_) << "\n";
        f << "relocating " << static_cast<int>(relocating_) << "\n";
        f << "hp";
        for (int i = 0; i < kMaxPlayers; ++i)
            f << " " << hp_[i];
        f << "\n";
        f << "placed " << placed_ << "\n";
        f << "winner " << (winner_.has_value() ? static_cast<int>(*winner_) : -1) << "\n";
        f << "cells\n";
        for (int y = 0; y < board_.height(); ++y)
        {
            for (int x = 0; x < board_.width(); ++x)
                f << static_cast<int>(board_.get(x, y)) << ' ';
            f << '\n';
        }
        f.flush(); // détecte les erreurs d'écriture avant de confirmer la sauvegarde.
        if (!f)
            return false;
        f.close(); // la fermeture peut aussi signaler une erreur d'écriture différée.
        return static_cast<bool>(f);
    }

    std::optional<Game> Game::loadFromFile(const std::string &path)
    {
        std::ifstream f(toFsPath(path), std::ios::binary);
        if (!f)
            return std::nullopt;
        std::string tag, key;
        int version = 0, mode = 0, w = 0, h = 0, players = 2, phaseValue = 0, cur = 0, reloc = 0, placed = 0, win = -1;
        int hp[kMaxPlayers] = {kMaxHitPoints, kMaxHitPoints, kMaxHitPoints, kMaxHitPoints};
        if (!(f >> tag >> version) || tag != "NERVOUS_SAVE" || (version < kOldestSaveVersion || version > kCurrentSaveVersion))
            return std::nullopt;
        if (!(f >> key >> mode) || key != "mode" || !(f >> key >> w >> h) || key != "size")
            return std::nullopt;
        if (version >= kPlayerCountSaveVersion)
        {
            if (!(f >> key >> players) || key != "players" || players < 2 || players > 4)
                return std::nullopt;
        }
        if (version >= kPlayerNamesSaveVersion)
        {
            if (!(f >> key) || key != "names")
                return std::nullopt;
            std::string name;
            for (int i = 0; i < kMaxPlayers; ++i)
                if (!(f >> std::quoted(name)))
                    return std::nullopt;
        }
        if (!(f >> key >> phaseValue) || key != "phase" || !(f >> key >> cur) || key != "current" || !(f >> key >> reloc) || key != "relocating")
            return std::nullopt;
        if (!(f >> key) || key != "hp")
            return std::nullopt;
        if (!(f >> hp[0] >> hp[1]))
            return std::nullopt;
        if (version >= kPlayerCountSaveVersion && !(f >> hp[2] >> hp[3]))
            return std::nullopt;
        if (!(f >> key >> placed) || key != "placed" || !(f >> key >> win) || key != "winner" || !(f >> key) || key != "cells")
            return std::nullopt;
        if (version == kOldestSaveVersion)
        {
            // Les phases ajoutees en version 2 decalent les valeurs des phases historiques.
            if (phaseValue == 2)
                phaseValue = static_cast<int>(Phase::PlaySquares);
            else if (phaseValue == 3)
                phaseValue = static_cast<int>(Phase::RelocateBase);
            else if (phaseValue == 4)
                phaseValue = static_cast<int>(Phase::GameOver);
        }
        if (phaseValue < 0 || phaseValue > static_cast<int>(Phase::GameOver) || cur < 0 || cur >= players ||
            reloc < 0 || reloc >= players || placed < 0 || placed > detail::kMaxSquaresPerTurn || (win != -1 && (win < 0 || win >= players)))
            return std::nullopt;
        try
        {
            Game candidate(w, h, players);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    int v = 0;
                    if (!(f >> v) || v < 0 || v > static_cast<int>(version == kOldestSaveVersion ? Cell::Base2 : Cell::Base4))
                        return std::nullopt;
                    candidate.board_.set(x, y, static_cast<Cell>(v));
                }
            candidate.phase_ = static_cast<Phase>(phaseValue);
            candidate.current_ = static_cast<Player>(cur);
            candidate.relocating_ = static_cast<Player>(reloc);
            candidate.placed_ = placed;
            for (int i = 0; i < kMaxPlayers; ++i)
                candidate.hp_[i] = hp[i];
            if (win >= 0)
                candidate.winner_ = static_cast<Player>(win);
            for (int i = 0; i < players; ++i)
                if (hp[i] < 0 || hp[i] > kMaxHitPoints)
                    return std::nullopt;
            for (int i = players; i < kMaxPlayers; ++i)
                if (version >= kPlayerCountSaveVersion && hp[i] != kMaxHitPoints)
                    return std::nullopt;

            auto validBase = [&](Player p, bool expected)
            {
                int count = 0, minX = w, minY = h, maxX = -1, maxY = -1;
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x)
                        if (candidate.board_.get(x, y) == baseOf(p))
                        {
                            ++count;
                            minX = std::min(minX, x);
                            minY = std::min(minY, y);
                            maxX = std::max(maxX, x);
                            maxY = std::max(maxY, y);
                        }
                if (!expected)
                    return count == 0;
                if (count != detail::kBaseArea || maxX - minX != detail::kMinBaseExtent || maxY - minY != detail::kMinBaseExtent)
                    return false;
                for (int y = minY; y <= maxY; ++y)
                    for (int x = minX; x <= maxX; ++x)
                        if (candidate.board_.get(x, y) != baseOf(p))
                            return false;
                return true;
            };
            const Phase phase = candidate.phase_;
            const int phaseIndex = static_cast<int>(phase);
            const bool setup = phaseIndex < static_cast<int>(Phase::PlaySquares);
            int squareCount = 0, currentSquares = 0;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    Cell c = candidate.board_.get(x, y);
                    bool known = false;
                    for (int i = 0; i < players; ++i)
                    {
                        known = known || c == squareOf(static_cast<Player>(i)) || c == baseOf(static_cast<Player>(i));
                        if (c == squareOf(static_cast<Player>(i)))
                        {
                            ++squareCount;
                            if (c == squareOf(candidate.current_))
                                ++currentSquares;
                        }
                    }
                    if (c != Cell::Empty && !known)
                        return std::nullopt;
                }
            if (placed > squareCount || placed > currentSquares)
                return std::nullopt;
            if (setup)
            {
                const int expectedBases = phaseIndex;
                if (phaseIndex >= players || candidate.current_ != static_cast<Player>(phaseIndex) || placed != 0 || candidate.winner_)
                    return std::nullopt;
                for (int i = 0; i < players; ++i)
                {
                    const bool required = (i < expectedBases && hp[i] > 0);
                    if (!validBase(static_cast<Player>(i), required) && !(hp[i] == 0 && (validBase(static_cast<Player>(i), false) || validBase(static_cast<Player>(i), true))))
                        return std::nullopt;
                }
                for (int i = 0; i < players; ++i)
                    if (hp[i] < 0 || hp[i] > kMaxHitPoints)
                        return std::nullopt;
                if (squareCount != 0)
                    return std::nullopt;
            }
            else
            {
                for (int i = 0; i < players; ++i)
                {
                    if (hp[i] > 0 && !validBase(static_cast<Player>(i), true))
                        return std::nullopt;
                    if (hp[i] == 0 && !validBase(static_cast<Player>(i), true) && !validBase(static_cast<Player>(i), false))
                        return std::nullopt;
                }
                if ((phase == Phase::PlaySquares && placed > detail::kMaxSquaresBeforeRelocation) || (phase == Phase::RelocateBase && placed == 0))
                    return std::nullopt;
                if (phase == Phase::RelocateBase && (!rules::isEnclosed(candidate.board_, candidate.relocating_) || rules::legalRelocations(candidate.board_, candidate.relocating_).empty()))
                    return std::nullopt;
                if (phase == Phase::GameOver)
                {
                    if (!candidate.winner_ || hp[static_cast<int>(*candidate.winner_)] == 0)
                        return std::nullopt;
                }
                else if (candidate.winner_)
                    return std::nullopt;
            }
            return candidate;
        }
        catch (const std::exception &)
        {
            return std::nullopt;
        }
    }

    void Game::restoreNetworkState(int players, Phase phase, Player current, Player relocating, int placed, const int hp[kMaxPlayers], const std::vector<int> &cells, int winner)
    {
        if (players < 2 || players > kMaxPlayers || cells.size() != static_cast<size_t>(board_.width() * board_.height()) ||
            static_cast<int>(phase) < 0 || static_cast<int>(phase) > static_cast<int>(Phase::GameOver) ||
            static_cast<int>(current) >= players || static_cast<int>(relocating) >= players ||
            placed < 0 || placed > detail::kMaxSquaresPerTurn || winner < -1 || winner >= players)
            throw std::invalid_argument("Invalid network game state");
        setPlayerCount(players);
        phase_ = phase;
        current_ = current;
        relocating_ = relocating;
        placed_ = placed;
        winner_ = winner >= 0 ? std::optional<Player>(static_cast<Player>(winner)) : std::nullopt;
        for (int i = 0; i < kMaxPlayers; ++i)
        {
            if (hp[i] < 0 || hp[i] > kMaxHitPoints)
                throw std::invalid_argument("Invalid network hit points");
            hp_[i] = hp[i];
        }
        for (int y = 0; y < board_.height(); ++y)
            for (int x = 0; x < board_.width(); ++x)
            {
                const int v = cells[static_cast<size_t>(y * board_.width() + x)];
                if (v < 0 || v > static_cast<int>(Cell::Base4))
                    throw std::invalid_argument("Invalid network cell");
                board_.set(x, y, static_cast<Cell>(v));
            }
    }

} // namespace ng
