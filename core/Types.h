#pragma once
#include <string>

namespace ng
{

    // Bornes partagées pour toutes les grilles du jeu.
    constexpr int kMinGridDimension = 15;
    constexpr int kMaxGridDimension = 100;
    constexpr int kMaxHitPoints = 4;

    constexpr int kMaxPlayers = 4;
    enum class Player
    {
        One = 0,
        Two = 1,
        Three = 2,
        Four = 3
    };
    // Adversaire historique du mode 1v1; le moteur multijoueur parcourt explicitement les sièges.
    inline Player opponent(Player p) { return p == Player::One ? Player::Two : Player::One; }
    inline const char *playerColorName(Player p)
    {
        static const char *n[] = {"bleu", "rouge", "vert", "jaune"};
        return n[static_cast<int>(p)];
    }
    enum class Cell : unsigned char
    {
        Empty,
        Square1,
        Square2,
        Base1,
        Base2,
        Square3,
        Square4,
        Base3,
        Base4
    };
    inline Cell squareOf(Player p)
    {
        static const Cell c[] = {Cell::Square1, Cell::Square2, Cell::Square3, Cell::Square4};
        return c[static_cast<int>(p)];
    }
    inline Cell baseOf(Player p)
    {
        static const Cell c[] = {Cell::Base1, Cell::Base2, Cell::Base3, Cell::Base4};
        return c[static_cast<int>(p)];
    }

    struct Pos
    {
        int x = 0;
        int y = 0;
        bool operator==(const Pos &o) const { return x == o.x && y == o.y; }
    };

    // Résultat d'une tentative d'action : sert à expliquer les refus (D4).
    enum class Result
    {
        Ok,
        GameOver,
        WrongPhase,           // action non permise dans la phase actuelle
        OutOfBounds,          // hors de la grille
        OccupiedCell,         // case déjà occupée
        NotConnected,         // ne touche ni carré allié, ni base alliée, ni traversée valide
        ThickWall,            // mur adverse d'épaisseur >= 2 (ou coude)
        BaseTooClose,         // base trop proche de la base adverse
        BaseOverlap,          // base qui chevauche quelque chose
        BaseNotAccessible,    // base déplacée inaccessible à l'adversaire
        MustRelocateBase,     // la base est enfermée : déplacement obligatoire
        MaxPlacementsReached, // déjà 2 carrés posés ce tour
        NeedAtLeastOne        // fin de tour sans aucune pose (interdit, R49)
    };

    std::string describe(Result r);

} // namespace ng