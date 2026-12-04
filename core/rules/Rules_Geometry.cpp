#include "Rules_Internal.h"
#include <algorithm>

namespace ng::rules
{
    bool baseFitsInBoard(const Board &b, Pos tl)
    {
        return tl.x >= 0 && tl.y >= 0 && tl.x + detail::kBaseOffset < b.width() && tl.y + detail::kBaseOffset < b.height();
    }

    bool baseAreaIsEmpty(const Board &b, Pos tl)
    {
        for (int dy = 0; dy < detail::kBaseSide; ++dy)
        {
            for (int dx = 0; dx < detail::kBaseSide; ++dx)
            {
                if (!b.isEmpty(tl.x + dx, tl.y + dy))
                    return false;
            }
        }
        return true;
    }

    int gapBetweenBases(Pos a, Pos bb)
    {
        auto gap1d = [](int a0, int b0)
        {
            int a1 = a0 + detail::kBaseOffset, b1 = b0 + detail::kBaseOffset;
            if (b0 > a1)
                return b0 - a1 - 1;
            if (a0 > b1)
                return a0 - b1 - 1;
            return -1;
        };

        int gx = gap1d(a.x, bb.x);
        int gy = gap1d(a.y, bb.y);

        if (gx < 0 && gy < 0)
            return -1;
        return std::max(gx, gy);
    }

    bool findBase(const Board &b, Player p, Pos *tl)
    {
        for (int y = 0; y < b.height(); ++y)
        {
            for (int x = 0; x < b.width(); ++x)
            {
                if (b.isBaseOf(x, y, p))
                {
                    if (tl)
                        *tl = Pos{x, y};
                    return true;
                }
            }
        }
        return false;
    }

    bool baseDistanceOk(Pos a, Pos b, int minGap)
    {
        int g = gapBetweenBases(a, b);
        return g >= minGap; // g == -1 (chevauchement) est refusé car -1 < minGap
    }

    int damageForBase(const Board &b, Player p, Pos tl, Player *target)
    {
        for (int x = 0; x < detail::kBaseSide; ++x)
        {
            const int topY = tl.y - detail::kBaseOffset, bottomY = tl.y + detail::kBaseSide;
            if (b.inBounds(tl.x + x, topY))
            {
                for (int q = 0; q < detail::kPlayerCount; ++q)
                {
                    if (q != static_cast<int>(p) && b.isSquareOf(tl.x + x, topY, static_cast<Player>(q)))
                    {
                        if (target)
                            *target = static_cast<Player>(q);
                        return detail::kDamagePerHit;
                    }
                }
            }
            if (b.inBounds(tl.x + x, bottomY))
            {
                for (int q = 0; q < detail::kPlayerCount; ++q)
                {
                    if (q != static_cast<int>(p) && b.isSquareOf(tl.x + x, bottomY, static_cast<Player>(q)))
                    {
                        if (target)
                            *target = static_cast<Player>(q);
                        return detail::kDamagePerHit;
                    }
                }
            }
        }
        for (int y = 0; y < detail::kBaseSide; ++y)
        {
            const int leftX = tl.x - detail::kBaseOffset, rightX = tl.x + detail::kBaseSide;
            if (b.inBounds(leftX, tl.y + y))
            {
                for (int q = 0; q < detail::kPlayerCount; ++q)
                {
                    if (q != static_cast<int>(p) && b.isSquareOf(leftX, tl.y + y, static_cast<Player>(q)))
                    {
                        if (target)
                            *target = static_cast<Player>(q);
                        return detail::kDamagePerHit;
                    }
                }
            }
            if (b.inBounds(rightX, tl.y + y))
            {
                for (int q = 0; q < detail::kPlayerCount; ++q)
                {
                    if (q != static_cast<int>(p) && b.isSquareOf(rightX, tl.y + y, static_cast<Player>(q)))
                    {
                        if (target)
                            *target = static_cast<Player>(q);
                        return detail::kDamagePerHit;
                    }
                }
            }
        }
        return 0;
    }
}
