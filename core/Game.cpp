#include "Game.h"
#include <stdexcept>
#include <fstream>

namespace ng
{

    // ---------------------------------------------------------------------------
    // Sauvegarde / chargement
    // ---------------------------------------------------------------------------

    bool Game::saveToFile(const std::string &path, int mode) const
    {
        std::ofstream f(path);
        if (!f)
            return false;

        f << "NERVOUS_SAVE 1\n";
        f << "mode " << mode << "\n";
        f << "size " << board_.width() << " " << board_.height() << "\n";
        f << "phase " << static_cast<int>(phase_) << "\n";
        f << "current " << static_cast<int>(current_) << "\n";
        f << "relocating " << static_cast<int>(relocating_) << "\n";
        f << "hp " << hp_[0] << " " << hp_[1] << "\n";
        f << "placed " << placed_ << "\n";
        f << "winner " << (winner_.has_value() ? static_cast<int>(*winner_) : -1) << "\n";
        f << "cells\n";
        for (int y = 0; y < board_.height(); ++y)
        {
            for (int x = 0; x < board_.width(); ++x)
                f << static_cast<int>(board_.get(x, y)) << ' ';
            f << '\n';
        }
        return static_cast<bool>(f);
    }

    std::optional<Game> Game::loadFromFile(const std::string &path, int *modeOut)
    {
        std::ifstream f(path);
        if (!f)
            return std::nullopt;

        std::string tag, key;
        int version = 0, mode = 0, w = 0, h = 0;
        int phaseValue = 0, cur = 0, reloc = 0, hp0 = 0, hp1 = 0;
        int placed = 0, win = -1;

        if (!(f >> tag >> version) || tag != "NERVOUS_SAVE" || version != 1)
            return std::nullopt;
        if (!(f >> key >> mode) || key != "mode")
            return std::nullopt;
        if (!(f >> key >> w >> h) || key != "size")
            return std::nullopt;
        if (!(f >> key >> phaseValue) || key != "phase")
            return std::nullopt;
        if (!(f >> key >> cur) || key != "current")
            return std::nullopt;
        if (!(f >> key >> reloc) || key != "relocating")
            return std::nullopt;
        if (!(f >> key >> hp0 >> hp1) || key != "hp")
            return std::nullopt;
        if (!(f >> key >> placed) || key != "placed")
            return std::nullopt;
        if (!(f >> key >> win) || key != "winner")
            return std::nullopt;
        if (!(f >> key) || key != "cells")
            return std::nullopt;

        if (phaseValue < 0 || phaseValue > static_cast<int>(Phase::GameOver) ||
            cur < 0 || cur > 1 || reloc < 0 || reloc > 1 ||
            (win != -1 && win != 0 && win != 1))
            return std::nullopt;

        try
        {
            // Board vérifie la plage des dimensions avant toute allocation.
            Game candidate(w, h);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    int cellValue = 0;
                    if (!(f >> cellValue) || cellValue < 0 ||
                        cellValue > static_cast<int>(Cell::Base2))
                        return std::nullopt;
                    candidate.board_.set(x, y, static_cast<Cell>(cellValue));
                }

            candidate.phase_ = static_cast<Phase>(phaseValue);
            candidate.current_ = static_cast<Player>(cur);
            candidate.relocating_ = static_cast<Player>(reloc);
            candidate.hp_[0] = hp0;
            candidate.hp_[1] = hp1;
            candidate.placed_ = placed;
            if (win >= 0)
                candidate.winner_ = static_cast<Player>(win);

            // Compter et vérifier la forme exacte des bases, pas seulement leur présence.
            auto validBase = [&](Cell baseCell, bool expected)
            {
                int count = 0, minX = w, minY = h, maxX = -1, maxY = -1;
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x)
                        if (candidate.board_.get(x, y) == baseCell)
                        {
                            ++count;
                            if (x < minX)
                                minX = x;
                            if (x > maxX)
                                maxX = x;
                            if (y < minY)
                                minY = y;
                            if (y > maxY)
                                maxY = y;
                        }
                if (!expected)
                    return count == 0;
                if (count != 4 || maxX - minX != 1 || maxY - minY != 1 ||
                    minX < 0 || minY < 0 || maxX >= w || maxY >= h)
                    return false;
                for (int y = minY; y <= maxY; ++y)
                    for (int x = minX; x <= maxX; ++x)
                        if (candidate.board_.get(x, y) != baseCell)
                            return false;
                return true;
            };

            const Phase phase = candidate.phase_;
            int squareCount = 0;
            int currentSquareCount = 0;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const Cell cell = candidate.board_.get(x, y);
                    if (cell == Cell::Square1 || cell == Cell::Square2)
                    {
                        ++squareCount;
                        if (cell == squareOf(candidate.current_))
                            ++currentSquareCount;
                    }
                }
            if (placed > squareCount || placed > currentSquareCount)
                return std::nullopt;

            const bool setupP1 = phase == Phase::PlaceBaseP1;
            const bool setupP2 = phase == Phase::PlaceBaseP2;
            if (candidate.hp_[0] < 0 || candidate.hp_[0] > kMaxHitPoints ||
                candidate.hp_[1] < 0 || candidate.hp_[1] > kMaxHitPoints ||
                placed < 0 || placed > 2)
                return std::nullopt;
            if (setupP1 || setupP2)
            {
                if (candidate.hp_[0] != 4 || candidate.hp_[1] != 4 ||
                    candidate.relocating_ != Player::One || placed != 0 || candidate.winner_.has_value() ||
                    !validBase(Cell::Base1, setupP2) || !validBase(Cell::Base2, false))
                    return std::nullopt;
                if ((setupP1 && candidate.current_ != Player::One) ||
                    (setupP2 && candidate.current_ != Player::Two))
                    return std::nullopt;
                // Aucun carré ne peut exister avant le placement initial des deux bases.
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x)
                    {
                        Cell c = candidate.board_.get(x, y);
                        if (c == Cell::Square1 || c == Cell::Square2)
                            return std::nullopt;
                    }
            }
            else
            {
                if (!validBase(Cell::Base1, true) || !validBase(Cell::Base2, true))
                    return std::nullopt;
                if ((phase == Phase::PlaySquares && placed > 1) ||
                    (phase == Phase::RelocateBase && placed == 0))
                    return std::nullopt;
                if (phase == Phase::PlaySquares &&
                    (rules::isEnclosed(candidate.board_, Player::One) ||
                     rules::isEnclosed(candidate.board_, Player::Two)))
                    return std::nullopt;
                if (phase == Phase::RelocateBase)
                {
                    const Player first = candidate.current_;
                    const Player second = opponent(first);
                    const bool firstEnclosed = rules::isEnclosed(candidate.board_, first);
                    const Player expectedRelocation = firstEnclosed ? first : second;
                    if (candidate.relocating_ != expectedRelocation ||
                        !rules::isEnclosed(candidate.board_, candidate.relocating_) ||
                        rules::legalRelocations(candidate.board_, candidate.relocating_).empty())
                        return std::nullopt;
                }
                if (phase == Phase::GameOver)
                {
                    if (!candidate.winner_.has_value() ||
                        candidate.hp_[static_cast<int>(*candidate.winner_)] == 0)
                        return std::nullopt;
                    const int loserHp = candidate.hp_[static_cast<int>(opponent(*candidate.winner_))];
                    if ((candidate.hp_[0] == 0 || candidate.hp_[1] == 0) && loserHp != 0)
                        return std::nullopt;
                }
                else if (candidate.winner_.has_value() || candidate.hp_[0] == 0 || candidate.hp_[1] == 0)
                {
                    return std::nullopt;
                }
            }

            if (modeOut)
                *modeOut = mode;
            return candidate;
        }
        catch (const std::exception &)
        {
            return std::nullopt;
        }
    }

    // ---------------------------------------------------------------------------
    // Messages
    // ---------------------------------------------------------------------------

    std::string describe(Result r)
    {
        switch (r)
        {
        case Result::Ok:
            return "Action valide.";
        case Result::GameOver:
            return "La partie est terminée.";
        case Result::WrongPhase:
            return "Cette action n'est pas possible maintenant.";
        case Result::OutOfBounds:
            return "Case hors de la grille.";
        case Result::OccupiedCell:
            return "Cette case est déjà occupée.";
        case Result::NotConnected:
            return "Le carré doit toucher un de vos carrés ou votre base par un côté.";
        case Result::ThickWall:
            return "Mur adverse trop épais : on ne traverse qu'un mur d'une seule case.";
        case Result::BaseTooClose:
            return "Base trop proche de la base adverse.";
        case Result::BaseOverlap:
            return "La base doit tenir sur 4 cases libres dans la grille.";
        case Result::BaseNotAccessible:
            return "Cette position rendrait la base inaccessible à l'adversaire.";
        case Result::MustRelocateBase:
            return "Votre base est enfermée : vous devez la déplacer.";
        case Result::MaxPlacementsReached:
            return "Vous avez déjà posé 2 carrés ce tour.";
        case Result::NeedAtLeastOne:
            return "Vous devez poser au moins 1 carré.";
        }
        return "";
    }

    // ---------------------------------------------------------------------------
    // Construction / fin de partie
    // ---------------------------------------------------------------------------

    Game::Game(int width, int height) : board_(width, height) {}

    void Game::finish(Player winner)
    {
        winner_ = winner;
        phase_ = Phase::GameOver;
    }

    bool Game::baseWouldBeReachable(const Board &candidate, Player p) const
    {
        return rules::baseIsMutuallyReachable(candidate, p);
    }

    // ---------------------------------------------------------------------------
    // Aides pour l'interface
    // ---------------------------------------------------------------------------

    std::vector<Pos> Game::legalSquarePlacementsFor(Player p) const
    {
        std::vector<Pos> out;
        for (int y = 0; y < board_.height(); ++y)
            for (int x = 0; x < board_.width(); ++x)
            {
                Pos c{x, y};
                if (rules::canPlaceSquare(board_, p, c, nullptr))
                    out.push_back(c);
            }
        return out;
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
        std::vector<Pos> out;
        Pos other;
        const bool hasOther = rules::findBase(board_, opponent(current_), &other);
        Board copy = board_;
        for (int y = 0; y + 1 < board_.height(); ++y)
            for (int x = 0; x + 1 < board_.width(); ++x)
            {
                const Pos tl{x, y};
                if (!rules::baseAreaIsEmpty(board_, tl))
                    continue;
                if (hasOther && !rules::baseDistanceOk(tl, other, rules::kMinBaseGap))
                    continue;

                // Filtre O(1) : la base doit toucher au moins une case libre
                // à l'extérieur de son carré 2x2, sinon elle est enfermée.
                bool hasFreeNeighbour = false;
                for (int dy = -1; dy <= 2 && !hasFreeNeighbour; ++dy)
                    for (int dx = -1; dx <= 2 && !hasFreeNeighbour; ++dx)
                    {
                        const bool insideBase = (dx >= 0 && dx <= 1 && dy >= 0 && dy <= 1);
                        if (insideBase)
                            continue;
                        const int nx = x + dx, ny = y + dy;
                        if (board_.inBounds(nx, ny) && board_.isEmpty(nx, ny))
                            hasFreeNeighbour = true;
                    }
                if (!hasFreeNeighbour)
                    continue;

                for (int dy = 0; dy < 2; ++dy)
                    for (int dx = 0; dx < 2; ++dx)
                        copy.set(x + dx, y + dy, baseOf(current_));
                if (baseWouldBeReachable(copy, current_))
                    out.push_back(tl);
                for (int dy = 0; dy < 2; ++dy)
                    for (int dx = 0; dx < 2; ++dx)
                        copy.set(x + dx, y + dy, Cell::Empty);
            }
        return out;
    }

    // Actions

    Result Game::placeBase(Pos tl)
    {
        if (isOver())
            return Result::GameOver;
        if (phase_ != Phase::PlaceBaseP1 && phase_ != Phase::PlaceBaseP2)
            return Result::WrongPhase;
        if (!rules::baseFitsInBoard(board_, tl))
            return Result::BaseOverlap;
        if (!rules::baseAreaIsEmpty(board_, tl))
            return Result::BaseOverlap;

        Pos other;
        if (rules::findBase(board_, opponent(current_), &other) &&
            !rules::baseDistanceOk(tl, other, rules::kMinBaseGap))
            return Result::BaseTooClose;

        Board copy = board_;
        for (int dy = 0; dy < 2; ++dy)
            for (int dx = 0; dx < 2; ++dx)
                copy.set(tl.x + dx, tl.y + dy, baseOf(current_));
        if (!baseWouldBeReachable(copy, current_))
            return Result::BaseNotAccessible;

        board_ = copy;
        const int dmg = rules::damageForBase(board_, current_, tl);
        if (dmg > 0)
        {
            int &enemyHp = hp_[static_cast<int>(opponent(current_))];
            enemyHp -= dmg;
            if (enemyHp <= 0)
            {
                enemyHp = 0;
                finish(current_);
                return Result::Ok;
            }
        }
        if (phase_ == Phase::PlaceBaseP1)
        {
            phase_ = Phase::PlaceBaseP2;
            current_ = Player::Two;
        }
        else
        {
            phase_ = Phase::PlaySquares;
            current_ = Player::One;
            placed_ = 0;
        }
        return Result::Ok;
    }

    Result Game::placeSquare(Pos pos)
    {
        if (isOver())
            return Result::GameOver;
        if (phase_ == Phase::RelocateBase)
            return Result::MustRelocateBase;
        if (phase_ != Phase::PlaySquares)
            return Result::WrongPhase;
        if (placed_ >= 2)
            return Result::MaxPlacementsReached;

        Result why = Result::Ok;
        if (!rules::canPlaceSquare(board_, current_, pos, &why))
            return why;

        board_.set(pos, squareOf(current_));
        ++placed_;

        // R6 : dégâts immédiats sur la base adverse.
        const int dmg = rules::damageForPlacement(board_, current_, pos);
        if (dmg > 0)
        {
            int &enemyHp = hp_[static_cast<int>(opponent(current_))];
            enemyHp -= dmg;
            if (enemyHp <= 0)
            {
                enemyHp = 0;
                finish(current_);
                return Result::Ok;
            }
        }

        afterPlacementChecks();
        return Result::Ok;
    }

    Result Game::endTurn()
    {
        if (isOver())
            return Result::GameOver;
        if (phase_ == Phase::RelocateBase)
            return Result::MustRelocateBase;
        if (phase_ != Phase::PlaySquares)
            return Result::WrongPhase;
        if (placed_ < 1)
            return Result::NeedAtLeastOne; // R49

        current_ = opponent(current_);
        placed_ = 0;
        if (!rules::hasAnyLegalPlacement(board_, current_))
            finish(opponent(current_));
        return Result::Ok;
    }

    Result Game::relocateBase(Pos tl)
    {
        if (isOver())
            return Result::GameOver;
        if (phase_ != Phase::RelocateBase)
            return Result::WrongPhase;
        if (!rules::baseFitsInBoard(board_, tl))
            return Result::BaseOverlap;

        const Player mover = relocating_;
        Pos oldBase, enemyBase;
        if (!rules::findBase(board_, mover, &oldBase))
            return Result::WrongPhase;
        if (!rules::findBase(board_, opponent(mover), &enemyBase))
            return Result::WrongPhase;

        if (!rules::baseAreaIsEmpty(board_, tl))
            return Result::BaseOverlap;
        if (!rules::baseDistanceOk(tl, enemyBase, rules::kMinRelocateGap))
            return Result::BaseTooClose;

        // L'ancienne base devient des carrés ordinaires, puis la nouvelle base est posée.
        Board copy = board_;
        for (int dy = 0; dy < 2; ++dy)
            for (int dx = 0; dx < 2; ++dx)
                copy.set(oldBase.x + dx, oldBase.y + dy, squareOf(mover));
        for (int dy = 0; dy < 2; ++dy)
            for (int dx = 0; dx < 2; ++dx)
                copy.set(tl.x + dx, tl.y + dy, baseOf(mover));

        if (!rules::baseIsMutuallyReachable(copy, mover))
            return Result::BaseNotAccessible;

        board_ = copy;
        phase_ = Phase::PlaySquares;

        const int dmg = rules::damageForBase(board_, mover, tl);
        if (dmg > 0)
        {
            int &enemyHp = hp_[static_cast<int>(opponent(mover))];
            enemyHp -= dmg;
            if (enemyHp <= 0)
            {
                enemyHp = 0;
                finish(mover);
                return Result::Ok;
            }
        }

        checkEnclosures();
        if (!isOver() && phase_ == Phase::PlaySquares)
        {
            if (placed_ >= 2)
            {
                current_ = opponent(current_);
                placed_ = 0;
            }
            if (placed_ == 0 && !rules::hasAnyLegalPlacement(board_, current_))
                finish(opponent(current_));
        }
        return Result::Ok;
    }

    // ---------------------------------------------------------------------------
    // Logique interne
    // ---------------------------------------------------------------------------

    void Game::checkEnclosures()
    {
        // E1 : vérifié après chaque pose, pour les deux bases.
        // Une base doit être déplacée si l'adversaire ne peut plus l'atteindre.
        const Player order[2] = {current_, opponent(current_)};
        for (Player p : order)
        {
            // Pas de vérification tant que les deux bases ne sont pas posées.
            if (!rules::findBase(board_, p, nullptr) ||
                !rules::findBase(board_, opponent(p), nullptr))
                continue;

            if (!rules::isEnclosed(board_, p))
                continue;

            if (rules::legalRelocations(board_, p).empty())
            {
                // Aucune position légale : le propriétaire perd (F4 / R44).
                finish(opponent(p));
                return;
            }
            relocating_ = p;
            phase_ = Phase::RelocateBase;
            return;
        }
    }

    void Game::afterPlacementChecks()
    {
        checkEnclosures();
        if (isOver() || phase_ == Phase::RelocateBase)
            return;

        // R49/F : si le joueur courant a posé ses 2 carrés, le tour passe.
        if (placed_ >= 2)
        {
            current_ = opponent(current_);
            placed_ = 0;
            if (!rules::hasAnyLegalPlacement(board_, current_))
                finish(opponent(current_));
        }
    }

} // namespace ng