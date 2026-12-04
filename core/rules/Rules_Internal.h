#pragma once

#include "Rules.h"

namespace ng::rules::detail
{
    inline constexpr int kDirectionCount = 4;
    inline constexpr int kPlayerCount = 4;
    inline constexpr int kBaseSide = 2;
    inline constexpr int kBaseOffset = kBaseSide - 1;
    inline constexpr int kBaseOutsideOffset = kBaseSide;
    inline constexpr int kDamagePerHit = 1;
    inline constexpr int kNeighborhoodRadius = 1;
    inline constexpr int kMaxPlacementDistance = 2;
    inline constexpr int kThinWallThickness = 1;
    inline constexpr int kDx[kDirectionCount] = {1, -1, 0, 0};
    inline constexpr int kDy[kDirectionCount] = {0, 0, 1, -1};

    inline bool isEnemySquareCell(Cell cell, Player p)
    {
        for (int playerIndex = 0; playerIndex < kPlayerCount; ++playerIndex)
            if (playerIndex != static_cast<int>(p) && cell == squareOf(static_cast<Player>(playerIndex)))
                return true;
        return false;
    }

    inline bool isEnemyBaseCell(Cell cell, Player p)
    {
        for (int playerIndex = 0; playerIndex < kPlayerCount; ++playerIndex)
            if (playerIndex != static_cast<int>(p) && cell == baseOf(static_cast<Player>(playerIndex)))
                return true;
        return false;
    }

    inline bool isEnemyCell(const Board &b, Player p, int x, int y)
    {
        if (!b.inBounds(x, y))
            return false;
        const Cell cell = b.get(x, y);
        for (int i = 0; i < kPlayerCount; ++i)
            if (i != static_cast<int>(p) && (cell == squareOf(static_cast<Player>(i)) || cell == baseOf(static_cast<Player>(i))))
                return false;
        return true;
    }

    inline bool isEnemySquare(const Board &b, Player p, int x, int y)
    {
        if (!b.inBounds(x, y))
            return false;
        const Cell cell = b.get(x, y);
        for (int i = 0; i < kPlayerCount; ++i)
            if (i != static_cast<int>(p) && cell == squareOf(static_cast<Player>(i)))
                return true;
        return false;
    }

    inline bool touchesAllySide(const Board &b, Player p, int x, int y)
    {
        for (int direction = 0; direction < kDirectionCount; ++direction)
        {
            const int nx = x + kDx[direction];
            const int ny = y + kDy[direction];
            if (b.inBounds(nx, ny) && b.isOwnedBy(nx, ny, p))
                return true;
        }
        return false;
    }

    inline int thicknessInAxis(const Board &b, Player p, int x, int y, int dx, int dy)
    {
        int count = 0;
        while (b.inBounds(x, y) && isEnemyCell(b, p, x, y))
        {
            ++count;
            x += dx;
            y += dy;
        }
        return count;
    }

    inline bool crossesThinWallFrom(const Board &b, Player p, Pos target, int dx, int dy)
    {
        const int wallX = target.x - dx, wallY = target.y - dy;
        const int baseX = wallX - dx, baseY = wallY - dy;
        if (!b.inBounds(wallX, wallY) || !b.inBounds(baseX, baseY))
            return false;
        if (!isEnemySquare(b, p, wallX, wallY))
            return false;
        if (thicknessInAxis(b, p, wallX, wallY, -dx, -dy) != kThinWallThickness)
            return false;
        return b.isOwnedBy(baseX, baseY, p) && touchesAllySide(b, p, wallX, wallY);
    }
}
