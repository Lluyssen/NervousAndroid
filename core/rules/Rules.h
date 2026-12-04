#pragma once
#include <vector>
#include "Board.h"
#include "Types.h"

namespace ng
{

        // Fonctions de règles pures : elles lisent le plateau sans le modifier.
        namespace rules
        {

                constexpr int kMinBaseGap = 4;     // règle demandée : 4 cases vides au placement initial
                constexpr int kMinRelocateGap = 4; // 4 cases vides minimum au déplacement
                constexpr int kMinGrid = ::ng::kMinGridDimension;
                constexpr int kMaxGrid = ::ng::kMaxGridDimension;

                // Base 2x2 dont (x,y) est le coin haut-gauche
                bool baseFitsInBoard(const Board &b, Pos topLeft);

                // Vrai si les 4 cases de la base (x,y)-(x+1,y+1) sont toutes vides
                bool baseAreaIsEmpty(const Board &b, Pos topLeft);

                // Nombre de cases libres séparant les empreintes 2x2 : max(gx,gy) (Chebyshev)
                int gapBetweenBases(Pos aTopLeft, Pos bTopLeft);

                // Si on pose en "target" en venant de l'autre côté d'un mur adverse d'1 case
                bool canCrossInto(const Board &b, Player p, Pos target);

                // Vrai si le carré peut être posé en pos pour le joueur p (R19 + traversée)
                bool canPlaceSquare(const Board &b, Player p, Pos pos, Result *why = nullptr);

                // Nombre de dégâts infligés à la base adverse si p pose un carré en pos
                int damageForPlacement(const Board &b, Player p, Pos pos, Player *target = nullptr);

                // Vrai si la base du joueur "target" est accessible à l'adversaire
                bool isBaseProtected(const Board &b, Player target);

                // Vrai si la base du joueur "target" est enfermée
                bool isEnclosed(const Board &b, Player target);

                // Cherche le coin haut-gauche de la base du joueur p
                bool findBase(const Board &b, Player p, Pos *topLeft);

                // Liste des positions légales de déplacement de la base de p
                std::vector<Pos> legalRelocations(const Board &b, Player p);

                // Vrai si le joueur p a au moins une pose de carré légale
                bool hasAnyLegalPlacement(const Board &b, Player p);

                // Vrai si la base 'from' peut atteindre la base 'target' en passant par des cases vides ou des carrés
                bool floodReaches(const Board &b, Player from, Player target);

                // Test commun pour les bases : la nouvelle base de p doit être mutuellement atteignable
                bool baseIsMutuallyReachable(const Board &b, Player p);

                // Vrai si les deux bases sont à au moins minGap cases libres l'une de l'autre
                bool baseDistanceOk(Pos a, Pos b, int minGap);

                // Nombre de carrés adverses adjacents (côté uniquement) à la base de p en tl
                int damageForBase(const Board &b, Player p, Pos tl, Player *target = nullptr);

        } // namespace rules
} // namespace ng