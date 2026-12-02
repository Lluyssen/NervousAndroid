#include "Rules.h"
#include <algorithm>
#include <cstdint>
#include <vector>

namespace ng
{
    namespace rules
    {

        namespace
        {

            const int DX4[4] = {1, -1, 0, 0};
            const int DY4[4] = {0, 0, 1, -1};

            bool isEnemySquare(const Board &b, Player p, int x, int y)
            {
                return b.inBounds(x, y) && b.isSquareOf(x, y, opponent(p));
            }

            bool touchesAllySide(const Board &b, Player p, int x, int y)
            {
                for (int d = 0; d < 4; ++d)
                {
                    int nx = x + DX4[d], ny = y + DY4[d];
                    if (b.inBounds(nx, ny) && b.isOwnedBy(nx, ny, p))
                        return true;
                }
                return false;
            }

            int thicknessInAxis(const Board &b, Player p, int wx, int wy, int dx, int dy)
            {
                int count = 0;
                int x = wx, y = wy;
                while (b.inBounds(x, y) &&
                       (b.get(x, y) == squareOf(opponent(p)) || b.get(x, y) == baseOf(opponent(p))))
                {
                    ++count;
                    x += dx;
                    y += dy;
                }
                return count;
            }

            bool crossesThinWallFrom(const Board &b, Player p, Pos target, int dx, int dy)
            {
                int wx = target.x - dx, wy = target.y - dy;
                int bx = wx - dx, by = wy - dy;
                if (!b.inBounds(wx, wy) || !b.inBounds(bx, by))
                    return false;
                if (!isEnemySquare(b, p, wx, wy))
                    return false;
                if (thicknessInAxis(b, p, wx, wy, -dx, -dy) != 1)
                    return false;
                if (!b.isOwnedBy(bx, by, p))
                    return false;
                return touchesAllySide(b, p, wx, wy);
            }

            // Espace de travail réutilisé par floodReaches (un par thread).
            struct FloodWorkspace
            {
                std::vector<Cell> cells;
                std::vector<std::uint8_t> goal, queued;
                std::vector<int> work;
            };

            FloodWorkspace &workspace()
            {
                static thread_local FloodWorkspace ws;
                return ws;
            }

            // État préparé une seule fois par relocalisation. La base ennemie et son
            // périmètre (goal) ne changent pas pendant la recherche.
            struct RelocPrep
            {
                int W = 0, H = 0;
                std::vector<std::uint8_t> goal; // cases vides voisines de la base ennemie
                std::vector<std::uint8_t> queued;
                std::vector<int> work;
                std::vector<int> touched; // cases modifiées pendant un flood (reset rapide)
            };

            // Marque dans 'reach' toutes les cases que p peut poser en partant de sa structure
            // actuelle (sans s'arrêter à la base ennemie). Appelée une seule fois par relocalisation.
            void floodMarkAll(RelocPrep &pr, std::vector<Cell> &cells, Player from,
                              std::vector<std::uint8_t> &reach)
            {
                const int W = pr.W, H = pr.H;
                const Cell mine = squareOf(from), enemy = squareOf(opponent(from));
                const Cell enemyBase = baseOf(opponent(from));
                const Cell ownBase = baseOf(from);

                auto inside = [&](int x, int y)
                { return x >= 0 && y >= 0 && x < W && y < H; };
                auto cellAt = [&](int x, int y)
                { return cells[static_cast<size_t>(y * W + x)]; };
                auto own = [&](int x, int y)
                {
                    if (!inside(x, y))
                        return false;
                    Cell c = cellAt(x, y);
                    return c == mine || c == ownBase;
                };
                auto enemySquare = [&](int x, int y)
                { return inside(x, y) && cellAt(x, y) == enemy; };
                auto touches = [&](int x, int y)
                {
                    for (int d = 0; d < 4; ++d)
                        if (own(x + DX4[d], y + DY4[d]))
                            return true;
                    return false;
                };
                auto canPlace = [&](int x, int y)
                {
                    if (!inside(x, y) || cellAt(x, y) != Cell::Empty)
                        return false;
                    if (touches(x, y))
                        return true;
                    for (int d = 0; d < 4; ++d)
                    {
                        int dx = DX4[d], dy = DY4[d];
                        int wx = x - dx, wy = y - dy, bx = wx - dx, by = wy - dy;
                        if (!inside(wx, wy) || !inside(bx, by) || !enemySquare(wx, wy))
                            continue;
                        int tx = wx, ty = wy, count = 0;
                        while (inside(tx, ty) && (cellAt(tx, ty) == enemy || cellAt(tx, ty) == enemyBase))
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
                auto push = [&](int x, int y)
                {
                    if (!inside(x, y))
                        return;
                    size_t i = static_cast<size_t>(y * W + x);
                    if (!pr.queued[i] && cells[i] == Cell::Empty)
                    {
                        pr.queued[i] = 1;
                        pr.work.push_back(static_cast<int>(i));
                    }
                };
                auto pushAround = [&](int x, int y)
                {
                    for (int d = 0; d < 4; ++d)
                    {
                        push(x + DX4[d], y + DY4[d]);
                        push(x + 2 * DX4[d], y + 2 * DY4[d]);
                    }
                };

                pr.work.clear();
                for (int y = 0; y < H; ++y)
                    for (int x = 0; x < W; ++x)
                        if (own(x, y))
                            pushAround(x, y);

                while (!pr.work.empty())
                {
                    int i = pr.work.back();
                    pr.work.pop_back();
                    pr.queued[static_cast<size_t>(i)] = 0;
                    if (cells[static_cast<size_t>(i)] != Cell::Empty)
                        continue;
                    int x = i % W, y = i / W;
                    if (!canPlace(x, y))
                        continue;
                    reach[static_cast<size_t>(i)] = 1;
                    cells[static_cast<size_t>(i)] = mine;
                    pushAround(x, y);
                }
            }

            // Même logique que floodReaches(), sur un tampon 'cells' déjà préparé.
            // Le tampon est restauré en sortie : aucune copie complète de la grille.
            bool floodFromPrep(RelocPrep &pr, std::vector<Cell> &cells, Player from)
            {
                const int W = pr.W, H = pr.H;
                const Cell mine = squareOf(from), enemy = squareOf(opponent(from));
                const Cell enemyBase = baseOf(opponent(from));
                const Cell ownBase = baseOf(from);

                auto inside = [&](int x, int y)
                { return x >= 0 && y >= 0 && x < W && y < H; };
                auto cellAt = [&](int x, int y)
                { return cells[static_cast<size_t>(y * W + x)]; };
                auto own = [&](int x, int y)
                {
                    if (!inside(x, y))
                        return false;
                    Cell c = cellAt(x, y);
                    return c == mine || c == ownBase;
                };
                auto enemySquare = [&](int x, int y)
                { return inside(x, y) && cellAt(x, y) == enemy; };
                auto touches = [&](int x, int y)
                {
                    for (int d = 0; d < 4; ++d)
                        if (own(x + DX4[d], y + DY4[d]))
                            return true;
                    return false;
                };
                auto canPlace = [&](int x, int y)
                {
                    if (!inside(x, y) || cellAt(x, y) != Cell::Empty)
                        return false;
                    if (touches(x, y))
                        return true;
                    for (int d = 0; d < 4; ++d)
                    {
                        int dx = DX4[d], dy = DY4[d];
                        int wx = x - dx, wy = y - dy, bx = wx - dx, by = wy - dy;
                        if (!inside(wx, wy) || !inside(bx, by) || !enemySquare(wx, wy))
                            continue;
                        int tx = wx, ty = wy, count = 0;
                        while (inside(tx, ty) && (cellAt(tx, ty) == enemy || cellAt(tx, ty) == enemyBase))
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
                auto push = [&](int x, int y)
                {
                    if (!inside(x, y))
                        return;
                    size_t i = static_cast<size_t>(y * W + x);
                    if (!pr.queued[i] && cells[i] == Cell::Empty)
                    {
                        pr.queued[i] = 1;
                        pr.work.push_back(static_cast<int>(i));
                    }
                };
                auto pushAround = [&](int x, int y)
                {
                    for (int d = 0; d < 4; ++d)
                    {
                        push(x + DX4[d], y + DY4[d]);
                        push(x + 2 * DX4[d], y + 2 * DY4[d]);
                    }
                };

                pr.work.clear();
                pr.touched.clear();
                for (int y = 0; y < H; ++y)
                    for (int x = 0; x < W; ++x)
                        if (own(x, y))
                            pushAround(x, y);

                bool found = false;
                while (!pr.work.empty())
                {
                    int i = pr.work.back();
                    pr.work.pop_back();
                    pr.queued[static_cast<size_t>(i)] = 0;
                    if (cells[static_cast<size_t>(i)] != Cell::Empty)
                        continue;
                    int x = i % W, y = i / W;
                    if (!canPlace(x, y))
                        continue;
                    if (pr.goal[static_cast<size_t>(i)])
                    {
                        found = true;
                        break;
                    }
                    cells[static_cast<size_t>(i)] = mine;
                    pr.touched.push_back(i);
                    pushAround(x, y);
                }

                // Restauration : on remet uniquement les cases modifiées et on vide 'queued'.
                for (int i : pr.touched)
                    cells[static_cast<size_t>(i)] = Cell::Empty;
                for (int i : pr.work)
                    pr.queued[static_cast<size_t>(i)] = 0;
                pr.work.clear();
                return found;
            }

        } // namespace

        bool baseFitsInBoard(const Board &b, Pos tl)
        {
            return tl.x >= 0 && tl.y >= 0 && tl.x + 1 < b.width() && tl.y + 1 < b.height();
        }

        bool baseAreaIsEmpty(const Board &b, Pos tl)
        {
            for (int dy = 0; dy < 2; ++dy)
                for (int dx = 0; dx < 2; ++dx)
                    if (!b.isEmpty(tl.x + dx, tl.y + dy))
                        return false;
            return true;
        }

        int gapBetweenBases(Pos a, Pos bb)
        {
            auto gap1d = [](int a0, int b0)
            {
                int a1 = a0 + 1, b1 = b0 + 1;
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

        bool canCrossInto(const Board &b, Player p, Pos target)
        {
            for (int d = 0; d < 4; ++d)
                if (crossesThinWallFrom(b, p, target, DX4[d], DY4[d]))
                    return true;
            return false;
        }

        bool canPlaceSquare(const Board &b, Player p, Pos pos, Result *why)
        {
            auto fail = [&](Result r)
            { if (why) *why = r; return false; };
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
            for (int d = 0; d < 4; ++d)
            {
                int wx = pos.x - DX4[d], wy = pos.y - DY4[d];
                if (isEnemySquare(b, p, wx, wy))
                {
                    int thick = thicknessInAxis(b, p, wx, wy, -DX4[d], -DY4[d]);
                    if (thick >= 2)
                        return fail(Result::ThickWall);
                }
            }
            return fail(Result::NotConnected);
        }

        int damageForPlacement(const Board &b, Player p, Pos pos)
        {
            int dmg = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                {
                    if (dx == 0 && dy == 0)
                        continue;
                    const int nx = pos.x + dx, ny = pos.y + dy;
                    if (b.inBounds(nx, ny) && b.isBaseOf(nx, ny, opponent(p)))
                        ++dmg;
                }
            return dmg;
        }

        bool findBase(const Board &b, Player p, Pos *tl)
        {
            for (int y = 0; y < b.height(); ++y)
                for (int x = 0; x < b.width(); ++x)
                    if (b.isBaseOf(x, y, p))
                    {
                        if (tl)
                            *tl = Pos{x, y};
                        return true;
                    }
            return false;
        }

        bool isBaseProtected(const Board &b, Player target)
        {
            return floodReaches(b, opponent(target), target);
        }

        bool isEnclosed(const Board &b, Player target)
        {
            return !isBaseProtected(b, target);
        }

        bool floodReaches(const Board &b, Player from, Player target)
        {
            const int W = b.width(), H = b.height(), N = W * H;
            FloodWorkspace &ws = workspace();

            ws.cells.resize(static_cast<size_t>(N));
            ws.goal.assign(static_cast<size_t>(N), 0);
            ws.queued.assign(static_cast<size_t>(N), 0);
            ws.work.clear();
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                    ws.cells[static_cast<size_t>(y * W + x)] = b.get(x, y);

            bool anyGoal = false;
            const Cell targetCell = baseOf(target);
            for (int y = 0; y < H; ++y)
            {
                for (int x = 0; x < W; ++x)
                {
                    if (ws.cells[static_cast<size_t>(y * W + x)] != targetCell)
                        continue;
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx)
                        {
                            int gx = x + dx, gy = y + dy;
                            if ((dx || dy) && gx >= 0 && gy >= 0 && gx < W && gy < H)
                            {
                                size_t i = static_cast<size_t>(gy * W + gx);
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

            const Cell mine = squareOf(from), enemy = squareOf(opponent(from));
            const Cell enemyBase = baseOf(opponent(from));
            const Cell ownBase = baseOf(from);

            auto inside = [&](int x, int y)
            { return x >= 0 && y >= 0 && x < W && y < H; };
            auto cellAt = [&](int x, int y)
            { return ws.cells[static_cast<size_t>(y * W + x)]; };
            auto own = [&](int x, int y)
            {
                if (!inside(x, y))
                    return false;
                Cell c = cellAt(x, y);
                return c == mine || c == ownBase;
            };
            auto enemySquare = [&](int x, int y)
            { return inside(x, y) && cellAt(x, y) == enemy; };
            auto touches = [&](int x, int y)
            {
                for (int d = 0; d < 4; ++d)
                    if (own(x + DX4[d], y + DY4[d]))
                        return true;
                return false;
            };
            auto canPlace = [&](int x, int y)
            {
                if (!inside(x, y) || cellAt(x, y) != Cell::Empty)
                    return false;
                if (touches(x, y))
                    return true;
                for (int d = 0; d < 4; ++d)
                {
                    int dx = DX4[d], dy = DY4[d];
                    int wx = x - dx, wy = y - dy, bx = wx - dx, by = wy - dy;
                    if (!inside(wx, wy) || !inside(bx, by) || !enemySquare(wx, wy))
                        continue;
                    int tx = wx, ty = wy, count = 0;
                    while (inside(tx, ty) && (cellAt(tx, ty) == enemy || cellAt(tx, ty) == enemyBase))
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
            auto push = [&](int x, int y)
            {
                if (!inside(x, y))
                    return;
                size_t i = static_cast<size_t>(y * W + x);
                if (!ws.queued[i] && ws.cells[i] == Cell::Empty)
                {
                    ws.queued[i] = 1;
                    ws.work.push_back(static_cast<int>(i));
                }
            };
            auto pushAround = [&](int x, int y)
            {
                for (int d = 0; d < 4; ++d)
                {
                    push(x + DX4[d], y + DY4[d]);
                    push(x + 2 * DX4[d], y + 2 * DY4[d]);
                }
            };

            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                    if (own(x, y))
                        pushAround(x, y);

            while (!ws.work.empty())
            {
                int i = ws.work.back();
                ws.work.pop_back();
                ws.queued[static_cast<size_t>(i)] = 0;
                if (ws.cells[static_cast<size_t>(i)] != Cell::Empty)
                    continue;
                int x = i % W, y = i / W;
                if (!canPlace(x, y))
                    continue;
                if (ws.goal[static_cast<size_t>(i)])
                    return true;
                ws.cells[static_cast<size_t>(i)] = mine;
                pushAround(x, y);
            }
            return false;
        }

        bool baseIsMutuallyReachable(const Board &b, Player p)
        {
            Pos other;
            if (!findBase(b, opponent(p), &other))
                return true;
            return floodReaches(b, opponent(p), p);
        }

        std::vector<Pos> legalRelocations(const Board &b, Player p)
        {
            std::vector<Pos> result;
            Pos oldBase, enemyBase;
            if (!findBase(b, p, &oldBase))
                return result;
            if (!findBase(b, opponent(p), &enemyBase))
                return result;

            const int W = b.width(), H = b.height(), N = W * H;

            // 1. Grille de travail : l'ancienne base de p devient des carrés ordinaires.
            std::vector<Cell> cells(static_cast<size_t>(N));
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                    cells[static_cast<size_t>(y * W + x)] = b.get(x, y);
            for (int dy = 0; dy < 2; ++dy)
                for (int dx = 0; dx < 2; ++dx)
                    cells[static_cast<size_t>((oldBase.y + dy) * W + oldBase.x + dx)] = squareOf(p);

            // 2. Une seule fois : cases atteignables par p (flood depuis l'ensemble de ses cases),
            //    et périmètre vide de la base ennemie.
            //    reach[i] = 1 si p peut poser un carré sur i en partant de sa structure actuelle.
            std::vector<std::uint8_t> reach(static_cast<size_t>(N), 0);
            RelocPrep pr;
            pr.W = W;
            pr.H = H;
            pr.goal.assign(static_cast<size_t>(N), 0);
            pr.queued.assign(static_cast<size_t>(N), 0);
            const Cell enemyTarget = baseOf(opponent(p));
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                {
                    if (cells[static_cast<size_t>(y * W + x)] != enemyTarget)
                        continue;
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx)
                        {
                            const int gx = x + dx, gy = y + dy;
                            if ((dx || dy) && gx >= 0 && gy >= 0 && gx < W && gy < H)
                            {
                                const size_t i = static_cast<size_t>(gy * W + gx);
                                if (cells[i] == Cell::Empty)
                                    pr.goal[i] = 1;
                            }
                        }
                }

            // Flood unique : on marque toutes les cases que p peut poser, sans s'arrêter
            // à la base ennemie, pour connaître la zone accessible à p.
            bool anyGoal = false;
            for (size_t i = 0; i < pr.goal.size(); ++i)
                anyGoal = anyGoal || pr.goal[i];
            if (!anyGoal)
                return result;
            floodMarkAll(pr, cells, p, reach); // fonction à écrire : identique à floodFromPrep
                                               // mais sans sortie anticipée et qui remplit 'reach'.

            // 3. Pour chaque candidat : test local O(1).
            //    La nouvelle base est valide si l'un de ses 4 côtés touche une case de reach,
            //    ou un carré/base de p déjà atteignable, et si elle touche le périmètre ennemi.
            for (int y = 0; y + 1 < H; ++y)
            {
                for (int x = 0; x + 1 < W; ++x)
                {
                    const Pos tl{x, y};
                    const bool overlapsOld = (x < oldBase.x + 2 && x + 2 > oldBase.x &&
                                              y < oldBase.y + 2 && y + 2 > oldBase.y);
                    if (overlapsOld)
                        continue;
                    if (!baseAreaIsEmpty(b, tl))
                        continue;
                    if (!baseDistanceOk(tl, enemyBase, kMinRelocateGap))
                        continue;

                    bool ok = false;
                    for (int dy = -1; dy <= 2 && !ok; ++dy)
                        for (int dx = -1; dx <= 2 && !ok; ++dx)
                        {
                            const bool inside = (dx >= 0 && dx <= 1 && dy >= 0 && dy <= 1);
                            if (inside)
                                continue;
                            const int nx = x + dx, ny = y + dy;
                            if (nx < 0 || ny < 0 || nx >= W || ny >= H)
                                continue;
                            if (reach[static_cast<size_t>(ny * W + nx)])
                                ok = true;
                        }
                    if (ok)
                        result.push_back(tl);
                }
            }
            return result;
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
                    for (int d = 0; d < 4; ++d)
                    {
                        for (int k = 1; k <= 2; ++k)
                        {
                            int nx = x + k * DX4[d], ny = y + k * DY4[d];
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

        bool baseDistanceOk(Pos a, Pos b, int minGap)
        {
            int g = gapBetweenBases(a, b);
            return g >= minGap; // g == -1 (chevauchement) est refusé car -1 < minGap
        }

        int damageForBase(const Board &b, Player p, Pos tl)
        {
            int dmg = 0;
            for (int x = 0; x < 2; ++x)
            {
                if (b.inBounds(tl.x + x, tl.y - 1) && b.isSquareOf(tl.x + x, tl.y - 1, opponent(p)))
                    ++dmg;
                if (b.inBounds(tl.x + x, tl.y + 2) && b.isSquareOf(tl.x + x, tl.y + 2, opponent(p)))
                    ++dmg;
            }
            for (int y = 0; y < 2; ++y)
            {
                if (b.inBounds(tl.x - 1, tl.y + y) && b.isSquareOf(tl.x - 1, tl.y + y, opponent(p)))
                    ++dmg;
                if (b.inBounds(tl.x + 2, tl.y + y) && b.isSquareOf(tl.x + 2, tl.y + y, opponent(p)))
                    ++dmg;
            }
            return dmg;
        }

    } // namespace rules
} // namespace ng