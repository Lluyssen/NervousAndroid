# NervousGAME

<img src="menu.png" width="600" alt="Capture du jeu">

## Présentation

NervousGAME est un jeu de plateau sur grille, jouable hors ligne ou en réseau de 2 à 4 joueurs. Chaque joueur dispose d'une base carrée de 2 × 2 cases et étend son territoire en posant des carrés. La partie combine placement, dégâts aux bases et contrôle des accès. La grille mesure de 15 × 15 à 100 × 100 cases ; le menu l'initialise à 20 × 20.

Les joueurs sont identifiés par siège : joueur 1 bleu, joueur 2 rouge, joueur 3 vert et joueur 4 jaune. Chaque base commence avec 4 points de vie (PV).

## Règles

Légende des schémas : **B** = base, **X** = carré adverse, **O** = carré du joueur, **.** = case vide, **#** = case hors plateau ou bloquée.

| Règle | Explication | Schéma |
|---|---|---|
| Base | Une base est un carré de 2 × 2, soit quatre cases. Elle possède 4 PV. | <pre>B B<br>B B<br>4 cases — 4 PV</pre> |
| Écart entre les bases | Une base ne peut être posée qu'à au moins 5 blocs d'une base adverse (4 cases libres entre les deux). | <pre>B B . . . . . B B<br>B B . . . . . B B</pre> |
| Nombre de poses | Un tour permet de poser au maximum deux carrés. Il faut en poser au moins un avant de terminer le tour. | <pre>Tour : O → O O<br>Minimum avant fin : O</pre> |
| Pose adjacente | Une nouvelle case doit être vide et toucher par un côté une base ou un carré du joueur. | <pre>B B<br>B O</pre> |
| Traversée d'un mur mince | Un mur adverse d'une seule case d'épaisseur peut être traversé : le carré se pose de l'autre côté. | <pre>O X .<br>    ↑ poser ici</pre> |
| Mur trop épais | À partir de deux cases d'épaisseur, le mur ne peut pas être franchi. | <pre>O X X .<br>      ×</pre> |
| Dégâts | Un carré posé sur l'une des huit cases voisines d'une base adverse (4 faces et 4 angles) lui retire 1 PV. | <pre>. . . .<br>. B B .<br>. B B O<br>. . . .<br>O touche un angle</pre> |
| Base enfermée ou inaccessible | Si les huit voisines de la base sont occupées, ou si aucun adversaire ne peut l'atteindre, le propriétaire doit la déplacer. | <pre># # # #<br># B B #<br># B B #<br># # # #<br>8 voisines occupées</pre> |
| Déplacement de base | La base est déplacée vers un emplacement autorisé. L'ancienne empreinte devient quatre carrés ordinaires du propriétaire. | <pre>B B . . → O O . . <br>B B . . → O O B B<br>. . . .   . . B B</pre> |
| Aucun emplacement autorisé | Si aucun déplacement n'est possible, le joueur est éliminé. | <pre>B bloquée<br>aucun emplacement<br>→ défaite</pre> |

## Fonctionnalités

- **Menu** : parties hors ligne ou en ligne, nouvelle partie ou reprise si `save.txt` existe, réglage de la taille de grille (15 à 100), saisie du nom du joueur (16 caractères maximum).
- **Partie locale** : plusieurs joueurs sur le même écran.
- **Partie en ligne** : l'hôte lance automatiquement un serveur local ; les joueurs rejoignent un lobby de 2 à 4 sièges, puis l'hôte démarre la partie. Le serveur valide chaque action et la diffuse à tous les clients.
- **Reconnexion** : un joueur déconnecté garde son siège 60 secondes ; son client tente de se reconnecter et reçoit l'état complet de la partie.
- **Sauvegarde et reprise** : le menu pause propose de sauvegarder dans `save.txt` ou de revenir au menu. En réseau, seul l'hôte peut sauvegarder, et le fichier est écrit par le serveur.
- **Affichage** : plateau redimensionnable, zoom à la molette, déplacement de la vue, HUD avec cartes joueurs, barre d'état, animations de PV perdus et annonce d'élimination.

## Contrôles

- Clic gauche : placer une base, poser un carré ou déplacer une base selon la phase.
- **Espace** ou **Entrée** : terminer le tour.
- **Échap** : ouvrir ou fermer la pause (Retour jeu, Sauvegarder, Retour menu).
- **Flèches** ou **W/A/S/D** : déplacer la vue.
- **Home** ou **0** : réinitialiser la vue.
- **Molette** : zoom.
- **Bouton central** maintenu : déplacer la vue.
- Menu : Haut/Bas pour naviguer, Entrée ou Espace pour valider, Échap pour revenir.

## Déroulement d'une partie en ligne

1. L'hôte choisit « Héberger » ; le client lance `nervous_server` avec la taille de grille et se connecte à `127.0.0.1:5000`.
2. Chaque joueur envoie son nom (`NAME`). Le serveur répond `WELCOME` puis diffuse la liste du lobby (`LOBBY`).
3. L'hôte envoie `START_GAME`. Le serveur répartit les sièges, envoie `START` puis un `SNAPSHOT` à chacun.
4. Chaque action est envoyée au serveur, validée, puis rediffusée (`ACTION`) à tous.
5. En cas de déconnexion, le serveur envoie `PLAYER_LEFT` ; à la reconnexion, il renvoie `WELCOME` et `SNAPSHOT`, puis `PLAYER_RETURNED` aux autres.
6. Si l'hôte quitte, les autres reçoivent `HOST_LEFT` et reviennent au menu.

<img src="game.png" width="600" alt="Capture du jeu">

## Compilation et lancement

Depuis la racine du projet :

```bash
./start                  # compile le projet
./build/nervous_game     # lance le client
```

Il n'est pas nécessaire de lancer le serveur à la main : quand un joueur choisit d'héberger une partie, le client démarre automatiquement l'exécutable `nervous_server` situé à côté de lui, puis s'y connecte.

Le client accepte en option la taille de grille :

```bash
./build/nervous_game 30 30     # largeur hauteur, entiers entre 15 et 100
```

Sans argument, la grille est de 20 × 20 et peut être modifiée dans le menu.

## Dépendances

- **SDL 3** : fenêtre, rendu, événements et temporisation.
- **Bibliothèque standard C++** (C++17).
- **Sockets POSIX** pour le réseau (Linux, macOS).

## Architecture

Le projet se compose de deux exécutables qui partagent le même moteur de jeu :

- **`nervous_game`** : le client graphique (menu, partie, réseau).
- **`nervous_server`** : le serveur de partie, lancé automatiquement par le client qui héberge.

### Moteur de jeu

| Fichiers | Rôle |
|---|---|
| `Types.h` | Types communs : joueurs, cellules, positions, constantes (4 joueurs max, 4 PV, grille de 15 à 100). |
| `Board.h/.cpp` | Grille de cellules. |
| `Rules*.cpp`, `Rules.h` | Règles : placement, distances, parcours de l'accessibilité, dégâts, déplacement de base. |
| `Game.h/.cpp`, `Game_Turn.cpp`, `Game_Legal.cpp` | État de la partie : phases, tours, PV, éliminations, gagnant, listes de coups légaux. |
| `Game_Save.cpp` | Sauvegarde et chargement, restauration d'un état reçu du réseau. |

### Interface

| Fichiers | Rôle |
|---|---|
| `main.cpp` | Boucle principale : menu, création de la partie, lancement du serveur pour l'hôte, connexion, retour au menu. |
| `MenuScreen.h/.cpp` | Pages du menu : mode, nouvelle partie ou reprise, taille, nom. |
| `GameScreen*.cpp`, `GameScreen.h` | Écran de partie : entrées, dessin du plateau et du HUD, lobby, pause, animations, messages réseau, reconnexion. |

### Réseau

| Fichiers | Rôle |
|---|---|
| `Protocol.h/.cpp` | Messages texte échangés, encodage, décodage et application d'une action à une partie. |
| `NetClient.h/.cpp` | Connexion TCP côté client, réception non bloquante, file de messages. |
| `ServerProcess.h/.cpp` | Démarre et arrête le processus `nervous_server` à côté de l'exécutable du client (POSIX et Windows). |
| `Server.cpp` | Point d'entrée du serveur. |
| `GameServer.h/.cpp` | Serveur : lobby, sièges, validation des actions, diffusion, sauvegarde, reconnexion. |
| `Client.h/.cpp` | Connexion d'un joueur côté serveur : socket, tampon, nom, date de déconnexion. |
| `Socket.h/.cpp` | Création du socket d'écoute et nettoyage des noms. |
| `ServerConfig.h` | Constantes du serveur : 4 joueurs, 5 emplacements de connexion, délai de reconnexion de 60 s, fichier `save.txt`. |

## Protocole réseau

Les échanges sont des lignes de texte terminées par `\n` sur TCP.

**Client vers serveur**

| Message | Rôle |
|---|---|
| `NAME nom` | S'identifier |
| `START_GAME` | Lancer la partie (hôte) |
| `SAVE` | Sauvegarder (hôte) |
| `LEAVE_HOST` | Signaler le départ de l'hôte |
| `BASE x y` | Placer une base |
| `SQUARE x y` | Poser un carré |
| `RELOCATE x y` | Déplacer une base |
| `END` | Terminer le tour |

**Serveur vers client**

| Message | Rôle |
|---|---|
| `WELCOME siège largeur hauteur reprise hôte` | Accueil, siège attribué |
| `LOBBY n siège hôte longueur:nom …` | Liste des joueurs |
| `START nombre_de_joueurs` | Début de partie |
| `SNAPSHOT …` | État complet : dimensions, phase, joueur courant, PV, cellules |
| `ACTION siège action` | Action validée |
| `REJECT code` | Action refusée |
| `SAVED` | Sauvegarde effectuée |
| `PLAYER_LEFT siège` / `PLAYER_RETURNED siège` | Départ et retour d'un joueur |
| `HOST_LEFT` | L'hôte a quitté |

## Format de sauvegarde

Le fichier `save.txt` est un fichier texte, version 3 :

```text
NERVOUS_SAVE 3
mode <entier>
size <largeur> <hauteur>
players <nombre>
names "nom1" "nom2" "nom3" "nom4"
phase <entier>
current <entier>
relocating <entier>
hp <4 valeurs>
placed <entier>
winner <entier ou -1>
cells
<une ligne par rangée de la grille, valeurs séparées par des espaces>
```