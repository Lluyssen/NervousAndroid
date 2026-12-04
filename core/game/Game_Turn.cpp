#include "Game.h"
#include "Game_Internal.h"
#include "Rules.h"

namespace ng
{

    // Actions

    Result Game::placeBase(Pos tl)
    {
        if (isOver())
            return Result::GameOver;
        if (phase_ != Phase::PlaceBaseP1 && phase_ != Phase::PlaceBaseP2 && phase_ != Phase::PlaceBaseP3 && phase_ != Phase::PlaceBaseP4)
            return Result::WrongPhase;
        if (!rules::baseFitsInBoard(board_, tl))
            return Result::BaseOverlap;
        if (!rules::baseAreaIsEmpty(board_, tl))
            return Result::BaseOverlap;

        for (int i = 0; i < playerCount_; ++i)
        {
            Pos op;
            if (i != static_cast<int>(current_) && rules::findBase(board_, static_cast<Player>(i), &op) && !rules::baseDistanceOk(tl, op, rules::kMinBaseGap))
                return Result::BaseTooClose;
        }

        Board copy = board_;
        detail::setBaseArea(copy, tl, baseOf(current_));
        if (!baseWouldBeReachable(copy, current_))
            return Result::BaseNotAccessible;

        board_ = copy;
        Player damageTarget = current_;
        const int damage = rules::damageForBase(board_, current_, tl, &damageTarget);
        if (damage > 0)
        {
            damageEnemies(current_, damageTarget, damage);
            if (isOver())
                return Result::Ok;
        }
        int next = static_cast<int>(current_) + 1;
        while (next < playerCount_ && !isAlive(static_cast<Player>(next)))
            ++next;
        if (next < playerCount_)
        {
            current_ = static_cast<Player>(next);
            phase_ = static_cast<Phase>(static_cast<int>(Phase::PlaceBaseP1) + next);
        }
        else
        {
            phase_ = Phase::PlaySquares;
            current_ = nextAlive(static_cast<Player>(playerCount_ - 1));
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
        if (placed_ >= detail::kMaxSquaresPerTurn)
            return Result::MaxPlacementsReached;

        Result why = Result::Ok;
        if (!rules::canPlaceSquare(board_, current_, pos, &why))
            return why;

        board_.set(pos, squareOf(current_));
        ++placed_;

        // R6 : dégâts immédiats sur la base adverse.
        Player damageTarget = current_;
        const int damage = rules::damageForPlacement(board_, current_, pos, &damageTarget);
        if (damage > 0)
        {
            damageEnemies(current_, damageTarget, damage);
            if (isOver())
                return Result::Ok;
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

        current_ = nextAlive(current_);
        placed_ = 0;
        if (!rules::hasAnyLegalPlacement(board_, current_))
            finish(nextAlive(current_));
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
        Pos oldBase;
        if (!rules::findBase(board_, mover, &oldBase))
            return Result::WrongPhase;
        bool foundEnemy = false;
        for (int i = 0; i < playerCount_; ++i)
        {
            const Player other = static_cast<Player>(i);
            Pos enemyBase;
            if (other == mover || !rules::findBase(board_, other, &enemyBase))
                continue;
            foundEnemy = true;
            if (!rules::baseDistanceOk(tl, enemyBase, rules::kMinRelocateGap))
                return Result::BaseTooClose;
        }
        if (!foundEnemy)
            return Result::WrongPhase;
        if (!rules::baseAreaIsEmpty(board_, tl))
            return Result::BaseOverlap;

        // L'ancienne base devient des carrés ordinaires, puis la nouvelle base est posée.
        Board copy = board_;
        detail::setBaseArea(copy, oldBase, squareOf(mover));
        detail::setBaseArea(copy, tl, baseOf(mover));

        if (!rules::baseIsMutuallyReachable(copy, mover))
            return Result::BaseNotAccessible;

        board_ = copy;
        phase_ = Phase::PlaySquares;

        Player damageTarget = mover;
        const int damage = rules::damageForBase(board_, mover, tl, &damageTarget);
        if (damage > 0)
        {
            damageEnemies(mover, damageTarget, damage);
            if (isOver())
                return Result::Ok;
        }

        checkEnclosures();
        if (!isOver() && phase_ == Phase::PlaySquares)
        {
            if (placed_ >= detail::kMaxSquaresPerTurn)
            {
                current_ = nextAlive(current_);
                placed_ = 0;
            }
            if (placed_ == 0 && !rules::hasAnyLegalPlacement(board_, current_))
                finish(nextAlive(current_));
        }
        return Result::Ok;
    }

    void Game::checkEnclosures()
    {
        // E1 : vérifié après chaque pose, pour les deux bases.
        // Une base doit être déplacée si l'adversaire ne peut plus l'atteindre.
        for (int pi = 0; pi < playerCount_; ++pi)
        {
            Player p = static_cast<Player>((static_cast<int>(current_) + pi) % playerCount_);
            if (!isAlive(p) || !rules::findBase(board_, p, nullptr))
                continue;

            if (!rules::isEnclosed(board_, p))
                continue;

            if (rules::legalRelocations(board_, p).empty())
            {
                // Aucune position légale : le propriétaire perd (F4 / R44).
                finish(nextAlive(p));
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
        if (placed_ >= detail::kMaxSquaresPerTurn)
        {
            current_ = nextAlive(current_);
            placed_ = 0;
            if (!rules::hasAnyLegalPlacement(board_, current_))
                finish(nextAlive(current_));
        }
    }

} // namespace ng
