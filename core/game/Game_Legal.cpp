#include "Game.h"
#include "Game_Internal.h"
#include "Rules.h"

namespace ng
{

    bool Game::baseWouldBeReachable(const Board &candidate, Player p) const
    {
        return rules::baseIsMutuallyReachable(candidate, p);
    }

    std::vector<Pos> Game::legalSquarePlacementsFor(Player p) const
    {
        std::vector<Pos> placements;
        for (int y = 0; y < board_.height(); ++y)
            for (int x = 0; x < board_.width(); ++x)
            {
                Pos c{x, y};
                if (rules::canPlaceSquare(board_, p, c, nullptr))
                    placements.push_back(c);
            }
        return placements;
    }

    std::vector<Pos> Game::legalSquarePlacements() const
    {
        if (phase_ != Phase::PlaySquares)
            return {};
        return legalSquarePlacementsFor(current_);
    }

    std::vector<Pos> Game::legalBaseRelocations() const
    {
        if (phase_ != Phase::RelocateBase)
            return {};
        return rules::legalRelocations(board_, relocating_);
    }

    std::vector<Pos> Game::legalInitialBasePlacements() const
    {
        std::vector<Pos> placements;
        Board copy = board_;
        for (int y = 0; y + detail::kBaseSide - 1 < board_.height(); ++y)
            for (int x = 0; x + detail::kBaseSide - 1 < board_.width(); ++x)
            {
                const Pos tl{x, y};
                if (!rules::baseAreaIsEmpty(board_, tl))
                    continue;
                bool tooClose = false;
                for (int pi = 0; pi < playerCount_; ++pi)
                {
                    const Player other = static_cast<Player>(pi);
                    Pos otherBase;
                    if (other != current_ && rules::findBase(board_, other, &otherBase) && !rules::baseDistanceOk(tl, otherBase, rules::kMinBaseGap))
                    {
                        tooClose = true;
                        break;
                    }
                }
                if (tooClose)
                    continue;

                // Filtre O(1) : la base doit toucher au moins une case libre
                // à l'extérieur de son carré 2x2, sinon elle est enfermée.
                bool hasFreeNeighbour = false;
                for (int dy = -1; dy < detail::kBaseSide + 1 && !hasFreeNeighbour; ++dy)
                    for (int dx = -1; dx < detail::kBaseSide + 1 && !hasFreeNeighbour; ++dx)
                    {
                        const bool insideBase = (dx >= 0 && dx < detail::kBaseSide && dy >= 0 && dy < detail::kBaseSide);
                        if (insideBase)
                            continue;
                        const int nx = x + dx, ny = y + dy;
                        if (board_.inBounds(nx, ny) && board_.isEmpty(nx, ny))
                            hasFreeNeighbour = true;
                    }
                if (!hasFreeNeighbour)
                    continue;

                detail::setBaseArea(copy, tl, baseOf(current_));
                if (baseWouldBeReachable(copy, current_))
                    placements.push_back(tl);
                detail::setBaseArea(copy, tl, Cell::Empty);
            }
        return placements;
    }

} // namespace ng
