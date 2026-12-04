#include "Game.h"
#include <algorithm>
#include <stdexcept>

namespace ng
{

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

    Game::Game(int width, int height, int playerCount) : board_(width, height) { setPlayerCount(playerCount); }
    void Game::setPlayerCount(int n)
    {
        if (n < 2 || n > 4)
            throw std::invalid_argument("2..4 joueurs requis");
        playerCount_ = n;
        phase_ = Phase::PlaceBaseP1;
        current_ = Player::One;
    }
    int Game::aliveCount() const
    {
        int count = 0;
        for (int i = 0; i < playerCount_; ++i)
            if (hp_[i] > 0)
                ++count;
        return count;
    }
    Player Game::nextAlive(Player p) const
    {
        for (int k = 1; k <= playerCount_; ++k)
        {
            const Player candidate = static_cast<Player>((static_cast<int>(p) + k) % playerCount_);
            if (isAlive(candidate))
                return candidate;
        }
        return p;
    }
    void Game::eliminatePlayer(Player p)
    {
        const int seat = static_cast<int>(p);
        if (seat < 0 || seat >= playerCount_ || !isAlive(p) || isOver())
            return;
        hp_[seat] = 0; // Le plateau reste immuable: base et cases du siege sont conservees.
        if (aliveCount() <= 1)
        {
            if (aliveCount() == 1)
            {
                for (int i = 0; i < playerCount_; ++i)
                    if (isAlive(static_cast<Player>(i)))
                    {
                        finish(static_cast<Player>(i));
                        break;
                    }
            }
            else
                phase_ = Phase::GameOver;
            return;
        }
        if (phase_ == Phase::RelocateBase && relocating_ == p)
            phase_ = Phase::PlaySquares;
        if (phase_ == Phase::PlaySquares && current_ == p)
        {
            current_ = nextAlive(p);
            placed_ = 0;
        }
        if (phase_ >= Phase::PlaceBaseP1 && phase_ <= Phase::PlaceBaseP4 && current_ == p)
        {
            int next = seat + 1;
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
        }
    }

    void Game::damageEnemies(Player attacker, Player target, int damage)
    {
        if (damage <= 0 || target == attacker || static_cast<int>(target) < 0 ||
            static_cast<int>(target) >= playerCount_ || hp_[static_cast<int>(target)] <= 0)
            return;
        hp_[static_cast<int>(target)] = std::max(0, hp_[static_cast<int>(target)] - 1);
        if (aliveCount() <= 1)
        {
            for (int i = 0; i < playerCount_; ++i)
                if (hp_[i] > 0)
                {
                    finish(static_cast<Player>(i));
                    return;
                }
            phase_ = Phase::GameOver;
            return;
        }
        if (phase_ == Phase::PlaySquares && !isAlive(current_))
        {
            current_ = nextAlive(current_);
            placed_ = 0;
        }
        if (phase_ == Phase::RelocateBase && !isAlive(relocating_))
            phase_ = Phase::PlaySquares;
    }

    void Game::finish(Player winner)
    {
        winner_ = winner;
        phase_ = Phase::GameOver;
    }

} // namespace ng
