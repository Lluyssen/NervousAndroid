#include "Rules_Internal.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ng::rules
{
namespace
{
    struct FloodWorkspace
    {
        std::vector<Cell> cells;
        std::vector<std::uint8_t> goal;
        std::vector<std::uint8_t> queued;
        std::vector<int> work;
    };

    FloodWorkspace &workspace()
    {
        static thread_local FloodWorkspace instance;
        return instance;
    }
} // namespace

bool isBaseProtected(const Board &b, Player target)
{
    for (int q = 0; q < detail::kPlayerCount; ++q)
        if (q != static_cast<int>(target) &&
            findBase(b, static_cast<Player>(q), nullptr) &&
            floodReaches(b, static_cast<Player>(q), target))
            return true;

    return false;
}

bool isEnclosed(const Board &b, Player target)
{
    return !isBaseProtected(b, target);
}

bool floodReaches(const Board &b, Player from, Player target)
{
    const int W = b.width();
    const int H = b.height();
    const int N = W * H;

    FloodWorkspace &ws = workspace();

    ws.cells.resize(static_cast<std::size_t>(N));
    ws.goal.assign(static_cast<std::size_t>(N), 0);
    ws.queued.assign(static_cast<std::size_t>(N), 0);
    ws.work.clear();

    for (int y = 0; y < H; ++y)
    {
        for (int x = 0; x < W; ++x)
            ws.cells[static_cast<std::size_t>(y * W + x)] = b.get(x, y);
    }

    bool anyGoal = false;
    const Cell targetCell = baseOf(target);

    for (int y = 0; y < H; ++y)
    {
        for (int x = 0; x < W; ++x)
        {
            if (ws.cells[static_cast<std::size_t>(y * W + x)] != targetCell)
                continue;

            for (int dy = -detail::kNeighborhoodRadius; dy <= detail::kNeighborhoodRadius; ++dy)
            {
                for (int dx = -detail::kNeighborhoodRadius; dx <= detail::kNeighborhoodRadius; ++dx)
                {
                    const int gx = x + dx;
                    const int gy = y + dy;

                    if (!(dx || dy) || gx < 0 || gy < 0 || gx >= W || gy >= H)
                        continue;

                    const std::size_t i = static_cast<std::size_t>(gy * W + gx);

                    if (ws.cells[i] == Cell::Empty)
                    {
                        ws.goal[i] = 1;
                        anyGoal = true;
                    }
                }
            }
        }
    }

    if (!anyGoal)
        return false;

    const Cell mine = squareOf(from);
    const Cell ownBase = baseOf(from);

    const auto inside = [&](int x, int y)
    {
        return x >= 0 && y >= 0 && x < W && y < H;
    };

    const auto cellAt = [&](int x, int y)
    {
        return ws.cells[static_cast<std::size_t>(y * W + x)];
    };

    const auto own = [&](int x, int y)
    {
        if (!inside(x, y))
            return false;

        const Cell c = cellAt(x, y);
        return c == mine || c == ownBase;
    };

    const auto enemySquare = [&](int x, int y)
    {
        return inside(x, y) && detail::isEnemySquareCell(cellAt(x, y), from);
    };

    const auto touches = [&](int x, int y)
    {
        for (int d = 0; d < detail::kDirectionCount; ++d)
            if (own(x + detail::kDx[d], y + detail::kDy[d]))
                return true;

        return false;
    };

    const auto canPlace = [&](int x, int y)
    {
        if (!inside(x, y) || cellAt(x, y) != Cell::Empty)
            return false;

        if (touches(x, y))
            return true;

        for (int d = 0; d < detail::kDirectionCount; ++d)
        {
            const int dx = detail::kDx[d];
            const int dy = detail::kDy[d];
            const int wx = x - dx;
            const int wy = y - dy;
            const int bx = wx - dx;
            const int by = wy - dy;

            if (!inside(wx, wy) || !inside(bx, by) || !enemySquare(wx, wy))
                continue;

            int tx = wx;
            int ty = wy;
            int count = 0;

            while (inside(tx, ty) &&
                   (enemySquare(tx, ty) ||
                    detail::isEnemyBaseCell(cellAt(tx, ty), from)))
            {
                ++count;
                tx -= dx;
                ty -= dy;
            }

            if (count == 1 && own(bx, by) && touches(wx, wy))
                return true;
        }

        return false;
    };

    const auto push = [&](int x, int y)
    {
        if (!inside(x, y))
            return;

        const std::size_t i = static_cast<std::size_t>(y * W + x);

        if (!ws.queued[i] && ws.cells[i] == Cell::Empty)
        {
            ws.queued[i] = 1;
            ws.work.push_back(static_cast<int>(i));
        }
    };

    const auto pushAround = [&](int x, int y)
    {
        for (int d = 0; d < detail::kDirectionCount; ++d)
        {
            push(x + detail::kDx[d], y + detail::kDy[d]);
            push(
                x + detail::kMaxPlacementDistance * detail::kDx[d],
                y + detail::kMaxPlacementDistance * detail::kDy[d]);
        }
    };

    for (int y = 0; y < H; ++y)
    {
        for (int x = 0; x < W; ++x)
            if (own(x, y))
                pushAround(x, y);
    }

    while (!ws.work.empty())
    {
        const int i = ws.work.back();
        ws.work.pop_back();
        ws.queued[static_cast<std::size_t>(i)] = 0;

        if (ws.cells[static_cast<std::size_t>(i)] != Cell::Empty)
            continue;

        const int x = i % W;
        const int y = i / W;

        if (!canPlace(x, y))
            continue;

        if (ws.goal[static_cast<std::size_t>(i)])
            return true;

        ws.cells[static_cast<std::size_t>(i)] = mine;
        pushAround(x, y);
    }

    return false;
}

bool baseIsMutuallyReachable(const Board &b, Player p)
{
    for (int q = 0; q < detail::kPlayerCount; ++q)
        if (q != static_cast<int>(p) &&
            findBase(b, static_cast<Player>(q), nullptr) &&
            !floodReaches(b, static_cast<Player>(q), p))
            return false;

    return true;
}

} // namespace ng::rules