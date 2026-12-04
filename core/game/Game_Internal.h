#pragma once
#include "Board.h"

namespace ng::detail
{
    inline constexpr int kBaseSide = 2;
    inline constexpr int kMinBaseExtent = kBaseSide - 1;
    inline constexpr int kBaseArea = kBaseSide * kBaseSide;
    inline constexpr int kMaxSquaresPerTurn = 2;
    inline constexpr int kMaxSquaresBeforeRelocation = 1;

    inline void setBaseArea(Board &board, Pos topLeft, Cell value)
    {
        for (int dy = 0; dy < kBaseSide; ++dy)
        {
            for (int dx = 0; dx < kBaseSide; ++dx)
                board.set(topLeft.x + dx, topLeft.y + dy, value);
        }
    }
}
