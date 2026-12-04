#pragma once
#include <vector>
#include <optional>
#include <string>
#include "Board.h"
#include "Rules.h"
#include "Types.h"

namespace ng
{

    // Phases d'une partie.
    enum class Phase
    {
        PlaceBaseP1, // J1 place sa base
        PlaceBaseP2, // J2 place sa base
        PlaceBaseP3,
        PlaceBaseP4,
        PlaySquares,  // tour normal : poser 1 ou 2 carrés
        RelocateBase, // une base enfermée doit être déplacée (gratuit)
        GameOver
    };

    class Game
    {
    public:
        // Largeur et hauteur entre 15 et 100
        Game(int width, int height, int playerCount = 2);
        void setPlayerCount(int n);
        int playerCount() const { return playerCount_; }
        bool isAlive(Player p) const { return hp_[static_cast<int>(p)] > 0; }
        void eliminatePlayer(Player p);

        // Lecture de l'état
        const Board &board() const { return board_; }
        Phase phase() const { return phase_; }
        Player current() const { return current_; } // joueur dont c'est le tour
        int hp(Player p) const { return hp_[static_cast<int>(p)]; }
        int placedThisTurn() const { return placed_; }

        // Fin de partie : phase GameOver, ou un joueur à 0 PV
        bool isOver() const { return phase_ == Phase::GameOver || aliveCount() <= 1; }
        int aliveCount() const;

        // Gagnant, valable seulement si isOver() ET qu'un gagnant a été désigné.
        // Vide si la partie est nulle ou non terminée.
        std::optional<Player> winner() const { return winner_; }

        Player mustRelocatePlayer() const { return relocating_; }

        // Placement initial d'une base 
        Result placeBase(Pos topLeft);

        // Pose d'un carré
        Result placeSquare(Pos pos);

        // Fin du tour : exige au moins 1 pose 
        Result endTurn();

        // Déplacement d'une base enfermée
        Result relocateBase(Pos topLeft);

        std::vector<Pos> legalSquarePlacements() const;
        std::vector<Pos> legalBaseRelocations() const;
        // Placements légaux de la base du joueur courant en phase de mise en place
        std::vector<Pos> legalInitialBasePlacements() const;
        bool baseWouldBeReachable(const Board &candidate, Player p) const;
        std::vector<Pos> legalSquarePlacementsFor(Player p) const;
        Player winnerOrDefault() const { return winner_.value_or(Player::One); }

        Player actingPlayer() const { return phase_ == Phase::RelocateBase ? relocating_ : current_; }

        // mode = valeur entière de GameMode, stockée pour la reprise
        bool saveToFile(const std::string &path, int mode, const std::vector<std::string> &playerNames = {}) const;
        static std::optional<Game> loadFromFile(const std::string &path);
        void restoreNetworkState(int players, Phase phase, Player current, Player relocating, int placed, const int hp[kMaxPlayers], const std::vector<int> &cells, int winner);

    private:
        void afterPlacementChecks(); // dégâts déjà appliqués ; vérifie enfermement + blocage
        void finish(Player winner);
        void checkEnclosures(); // après chaque pose

        Board board_;
        Phase phase_ = Phase::PlaceBaseP1;
        Player current_ = Player::One;
        std::optional<Player> winner_; // vide tant que personne n'a gagné
        Player relocating_ = Player::One;
        int hp_[4] = {kMaxHitPoints, kMaxHitPoints, kMaxHitPoints, kMaxHitPoints};
        int playerCount_ = 2;
        Player nextAlive(Player p) const;
        void damageEnemies(Player attacker, Player target, int damage);
        int placed_ = 0;
    };

} // namespace ng