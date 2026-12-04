#include "Rules_Internal.h"

namespace ng::rules
{
    using detail::crossesThinWallFrom;
    using detail::isEnemySquare;
    using detail::thicknessInAxis;
    using detail::touchesAllySide;

    bool canCrossInto(const Board &b, Player p, Pos target)
    {
        for (int d = 0; d < detail::kDirectionCount; ++d)
            if (crossesThinWallFrom(b, p, target, detail::kDx[d], detail::kDy[d]))
                return true;
        return false;
    }

    bool canPlaceSquare(const Board &b, Player p, Pos pos, Result *why)
    {
        auto fail = [&](Result r)
        {
            if (why)
                *why = r;
            return false;
        };

        if (!b.inBounds(pos))
            return fail(Result::OutOfBounds);
        if (!b.isEmpty(pos.x, pos.y))
            return fail(Result::OccupiedCell);

        if (touchesAllySide(b, p, pos.x, pos.y))
        {
            if (why)
                *why = Result::Ok;
            return true;
        }
        if (canCrossInto(b, p, pos))
        {
            if (why)
                *why = Result::Ok;
            return true;
        }
        for (int d = 0; d < detail::kDirectionCount; ++d)
        {
            int wx = pos.x - detail::kDx[d], wy = pos.y - detail::kDy[d];
            if (isEnemySquare(b, p, wx, wy))
            {
                int thick = thicknessInAxis(b, p, wx, wy, -detail::kDx[d], -detail::kDy[d]);
                if (thick >= 2)
                    return fail(Result::ThickWall);
            }
        }
        return fail(Result::NotConnected);
    }

    int damageForPlacement(const Board &b, Player p, Pos pos, Player *target)
    {
        for (int dy = -detail::kNeighborhoodRadius; dy <= detail::kNeighborhoodRadius; ++dy)
            for (int dx = -detail::kNeighborhoodRadius; dx <= detail::kNeighborhoodRadius; ++dx)
            {
                if (dx == 0 && dy == 0)
                    continue;
                const int nx = pos.x + dx, ny = pos.y + dy;
                if (!b.inBounds(nx, ny))
                    continue;
                for (int q = 0; q < detail::kPlayerCount; ++q)
                {
                    if (q != static_cast<int>(p) && b.isBaseOf(nx, ny, static_cast<Player>(q)))
                    {
                        if (target)
                            *target = static_cast<Player>(q);
                        return detail::kDamagePerHit;
                    }
                }
            }
        return 0;
    }

    bool hasAnyLegalPlacement(const Board &b, Player p)
    {
        const int W = b.width(), H = b.height();
        for (int y = 0; y < H; ++y)
        {
            for (int x = 0; x < W; ++x)
            {
                if (!b.isOwnedBy(x, y, p))
                    continue;
                for (int d = 0; d < detail::kDirectionCount; ++d)
                {
                    for (int k = 1; k <= detail::kMaxPlacementDistance; ++k)
                    {
                        int nx = x + k * detail::kDx[d], ny = y + k * detail::kDy[d];
                        if (!b.inBounds(nx, ny))
                            continue;
                        if (canPlaceSquare(b, p, Pos{nx, ny}, nullptr))
                            return true;
                    }
                }
            }
        }
        return false;
    }
}
