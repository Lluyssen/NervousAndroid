#include "Rules_Internal.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ng::rules
{
    namespace
    {
        struct RelocPrep
        {
            int width = 0;
            int height = 0;
            std::vector<std::uint8_t> goal;
            std::vector<std::uint8_t> queued;
            std::vector<int> work;
        };

        struct FloodOps
        {
            RelocPrep &prep;
            std::vector<Cell> &cells;
            Player from;
            int width;
            int height;
            Cell mine;
            Cell ownBase;

            inline bool inside(int x, int y) const
            {
                return x >= 0 && y >= 0 && x < width && y < height;
            }

            inline Cell cellAt(int x, int y) const
            {
                return cells[static_cast<std::size_t>(y * width + x)];
            }

            inline bool own(int x, int y) const
            {
                if (!inside(x, y))
                    return false;

                const Cell cell = cellAt(x, y);
                return cell == mine || cell == ownBase;
            }

            inline bool enemySquare(int x, int y) const
            {
                return inside(x, y) &&
                       detail::isEnemySquareCell(cellAt(x, y), from);
            }

            inline bool touches(int x, int y) const
            {
                for (int d = 0; d < detail::kDirectionCount; ++d)
                    if (own(x + detail::kDx[d], y + detail::kDy[d]))
                        return true;

                return false;
            }

            inline bool canPlace(int x, int y) const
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

                    while (inside(tx, ty) && (enemySquare(tx, ty) || detail::isEnemyBaseCell(cellAt(tx, ty), from)))
                    {
                        ++count;
                        tx -= dx;
                        ty -= dy;
                    }

                    if (count == 1 && own(bx, by) && touches(wx, wy))
                        return true;
                }

                return false;
            }

            inline void push(int x, int y)
            {
                if (!inside(x, y))
                    return;

                const std::size_t index = static_cast<std::size_t>(y * width + x);

                if (!prep.queued[index] && cells[index] == Cell::Empty)
                {
                    prep.queued[index] = 1;
                    prep.work.push_back(static_cast<int>(index));
                }
            }

            inline void pushAround(int x, int y)
            {
                for (int d = 0; d < detail::kDirectionCount; ++d)
                {
                    push(x + detail::kDx[d], y + detail::kDy[d]);
                    push(x + detail::kMaxPlacementDistance * detail::kDx[d], y + detail::kMaxPlacementDistance * detail::kDy[d]);
                }
            }
        };

        inline void floodMarkAll(RelocPrep &prep, std::vector<Cell> &cells, Player from, std::vector<std::uint8_t> &reach)
        {
            FloodOps ops{ prep, cells, from, prep.width, prep.height, squareOf(from), baseOf(from)};

            prep.work.clear();

            for (int y = 0; y < prep.height; ++y)
            {
                for (int x = 0; x < prep.width; ++x)
                {
                    if (ops.own(x, y))
                        ops.pushAround(x, y);
                }
            }

            while (!prep.work.empty())
            {
                const int index = prep.work.back();
                prep.work.pop_back();
                prep.queued[static_cast<std::size_t>(index)] = 0;

                if (cells[static_cast<std::size_t>(index)] != Cell::Empty)
                    continue;

                const int x = index % prep.width;
                const int y = index / prep.width;

                if (!ops.canPlace(x, y))
                    continue;

                reach[static_cast<std::size_t>(index)] = 1;
                cells[static_cast<std::size_t>(index)] = ops.mine;
                ops.pushAround(x, y);
            }
        }
    } // namespace

    std::vector<Pos> legalRelocations(const Board &b, Player p)
    {
        std::vector<Pos> result;
        Pos oldBase;
        Pos enemyBase;
        std::vector<Pos> enemyBases;

        if (!findBase(b, p, &oldBase))
            return result;

        for (int q = 0; q < kMaxPlayers; ++q)
        {
            const Player other = static_cast<Player>(q);

            if (other != p && findBase(b, other, &enemyBase))
                enemyBases.push_back(enemyBase);
        }

        if (enemyBases.empty())
            return result;

        const int width = b.width();
        const int height = b.height();
        const int cellCount = width * height;

        // Copie de travail : l’ancienne base devient des carrés ordinaires.
        std::vector<Cell> cells(static_cast<std::size_t>(cellCount));

        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
                cells[static_cast<std::size_t>(y * width + x)] = b.get(x, y);
        }

        for (int dy = 0; dy < detail::kBaseSide; ++dy)
        {
            for (int dx = 0; dx < detail::kBaseSide; ++dx)
                cells[static_cast<std::size_t>((oldBase.y + dy) * width + oldBase.x + dx)] = squareOf(p);
        }

        // Prépare les cases vides voisines des bases ennemies.
        std::vector<std::uint8_t> reach(static_cast<std::size_t>(cellCount), 0);

        RelocPrep prep;
        prep.width = width;
        prep.height = height;
        prep.goal.assign(static_cast<std::size_t>(cellCount), 0);
        prep.queued.assign(static_cast<std::size_t>(cellCount), 0);

        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                bool enemyTarget = false;
                const std::size_t cellIndex =
                    static_cast<std::size_t>(y * width + x);

                for (int q = 0; q < detail::kPlayerCount; ++q)
                {
                    if (q != static_cast<int>(p) && cells[cellIndex] == baseOf(static_cast<Player>(q)))
                        enemyTarget = true;
                }

                if (!enemyTarget)
                    continue;

                for (int dy = -detail::kNeighborhoodRadius; dy <= detail::kNeighborhoodRadius; ++dy)
                {
                    for (int dx = -detail::kNeighborhoodRadius; dx <= detail::kNeighborhoodRadius; ++dx)
                    {
                        const int goalX = x + dx;
                        const int goalY = y + dy;

                        if ((!dx && !dy) || goalX < 0 || goalY < 0 || goalX >= width || goalY >= height)
                            continue;

                        const std::size_t goalIndex =
                            static_cast<std::size_t>(goalY * width + goalX);

                        if (cells[goalIndex] == Cell::Empty)
                            prep.goal[goalIndex] = 1;
                    }
                }
            }
        }

        bool anyGoal = false;

        for (std::size_t i = 0; i < prep.goal.size(); ++i)
        {
            if (prep.goal[i])
            {
                anyGoal = true;
                break;
            }
        }

        if (!anyGoal)
            return result;

        // Marque toutes les cases que p peut atteindre.
        floodMarkAll(prep, cells, p, reach);

        // Teste chaque emplacement possible de la nouvelle base.
        for (int y = 0; y + detail::kBaseOffset < height; ++y)
        {
            for (int x = 0; x + detail::kBaseOffset < width; ++x)
            {
                const Pos topLeft{x, y};

                const bool overlapsOld = x < oldBase.x + detail::kBaseSide && x + detail::kBaseSide > oldBase.x && y < oldBase.y + detail::kBaseSide && y + detail::kBaseSide > oldBase.y;

                if (overlapsOld || !baseAreaIsEmpty(b, topLeft))
                    continue;

                bool tooClose = false;

                for (const Pos enemy : enemyBases)
                {
                    if (!baseDistanceOk(topLeft, enemy, kMinRelocateGap))
                    {
                        tooClose = true;
                        break;
                    }
                }

                if (tooClose)
                    continue;

                bool valid = false;

                for (int dy = -detail::kBaseOffset; dy <= detail::kBaseSide && !valid; ++dy)
                {
                    for (int dx = -detail::kBaseOffset; dx <= detail::kBaseSide && !valid; ++dx)
                    {
                        const bool insideBase = dx >= 0 && dx <= detail::kBaseOffset && dy >= 0 && dy <= detail::kBaseOffset;

                        if (insideBase)
                            continue;

                        const int neighborX = x + dx;
                        const int neighborY = y + dy;

                        if (neighborX < 0 || neighborY < 0 ||
                            neighborX >= width || neighborY >= height)
                            continue;

                        const std::size_t neighborIndex =
                            static_cast<std::size_t>(neighborY * width + neighborX);

                        if (reach[neighborIndex])
                            valid = true;
                    }
                }

                if (valid)
                    result.push_back(topLeft);
            }
        }

        return result;
    }
} // namespace ng::rules