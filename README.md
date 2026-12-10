# NervousGAME

## Présentation

NervousGAME est un jeu de plateau sur grille, jouable hors ligne à deux sur le même écran ou en réseau de 2 à 4 joueurs. Chaque joueur dispose d’une base carrée de 2 × 2 cases et étend son territoire en posant des carrés. Les règles mêlent placement, dégâts aux bases et contrôle des chemins d’accès. La grille mesure de 15 × 15 à 100 × 100 cases ; le menu initialise ses dimensions à 20 × 20.

Les joueurs sont identifiés par siège : joueur 1 bleu, joueur 2 rouge, joueur 3 vert et joueur 4 jaune. Une base possède 4 points de vie (PV).

## Règles déduites du moteur

### Mise en place

- Les joueurs placent leur base à tour de rôle, dans l’ordre des sièges.
- Une base occupe un carré de 2 × 2 cases libres et doit tenir entièrement dans la grille.
- Les bases doivent être séparées d’au moins 4 cases libres selon la distance entre leurs empreintes 2 × 2 calculée dans le code par `max(gx, gy)` (écart séparant les empreintes sur chaque axe ; chevauchement refusé).
- Un placement initial est refusé si, après simulation, les bases adverses déjà posées ne peuvent pas atteindre la nouvelle base par propagation des placements légaux (test `baseIsMutuallyReachable` du moteur).

### Tour de jeu et pose des carrés

- À son tour, un joueur pose un ou deux carrés, mais doit en poser au moins un avant de terminer son tour.
- Un carré doit occuper une case vide et soit toucher par un côté un carré ou une base du joueur, soit franchir un carré adverse isolé dans l’axe : le mur doit toucher un carré adverse allié par un côté et un carré du joueur doit se trouver au-delà. Une épaisseur adverse d’au moins deux cases dans l’axe bloque cette traversée.
- Une pose inflige immédiatement 1 PV de dégâts à une base adverse située dans son voisinage (y compris en diagonale). Les PV ne descendent pas sous zéro.
- La base peut aussi infliger 1 PV de dégâts lorsqu’elle est posée ou déplacée à côté d’un carré adverse (voisinage par les côtés).
- Un joueur à 0 PV est éliminé. Le plateau reste conservé ; la partie se termine lorsqu’il ne reste qu’un joueur vivant.

### Enfermement et déplacement de base

- Après une pose, le moteur vérifie si une base est devenue inaccessible aux adversaires selon les règles de propagation des placements légaux. Le propriétaire doit alors déplacer sa base avant de reprendre les actions normales.
- Le déplacement est gratuit, vers une nouvelle empreinte 2 × 2 vide et à au moins 4 cases libres des bases adverses. Il doit aussi respecter les tests d’accessibilité mutuelle.
- L’ancienne empreinte de base devient quatre carrés ordinaires du propriétaire.
- Si aucune position de déplacement n’est légale, le propriétaire perd.
- Si le joueur dont c’est le tour n’a aucun placement légal, le moteur attribue la victoire au joueur vivant suivant.

> Les tests d’accessibilité et de traversée sont ceux des fonctions `ng::rules` ; cette description résume le comportement constaté dans le code, sans prétendre remplacer les règles complètes de conception.

## Fonctionnalités

- **Menu** : navigation hors ligne/en ligne, choix d’une nouvelle partie ou chargement lorsque `save.txt` est présent, réglage de la largeur et de la hauteur (15–100), saisie d’un nom réseau.
- **Partie locale** : mode 1 contre 1 sur le même écran.
- **Partie en ligne** : lobby avec 2 à 4 sièges, hôte, lancement de partie, actions validées par le serveur, notification de déconnexion et tentative de reconnexion. Le serveur conserve les sièges déconnectés pendant 60 secondes avant l’élimination. Le chemin réseau de l’application est codé sur `127.0.0.1:5000` ; l’interface fournie ne propose pas de saisie d’adresse d’hôte distant.
- **Sauvegarde/reprise** : menu de pause avec sauvegarde dans `save.txt` ou retour au menu. En réseau, seule la demande de l’hôte est autorisée et le fichier est écrit côté serveur. Le chargement est proposé depuis le menu si `save.txt` existe.
- **Affichage** : plateau redimensionnable, zoom à la molette et déplacement de la vue ; le HUD et les surbrillances sont rendus par `GameScreen`.

### Contrôles repérés dans `GameScreen_Input.cpp`

- Clic gauche sur le plateau : placer une base, un carré ou déplacer une base selon la phase courante.
- Espace ou Entrée : terminer le tour (le moteur refusera si aucune pose n’a encore été faite).
- Échap : ouvrir/fermer la pause ; le menu de pause propose « Retour jeu », « Sauvegarder » et « Retour menu ».
- Flèches ou **W/A/S/D** : déplacer la vue.
- **Home** ou **0** : réinitialiser la vue.
- Molette : zoomer/dézoomer, ancré au curseur sur la zone du plateau.
- Maintenir le bouton central de la souris et déplacer : déplacer la vue.

Le menu principal utilise Haut/Bas, Entrée ou Espace pour choisir, et Échap pour quitter/revenir. Sur l’écran de saisie du nom, les touches alphanumériques sont saisies, Retour arrière efface et Entrée valide. Les champs de dimensions acceptent la saisie clavier et les boutons −/+.

## Architecture

- **UI et écrans** : `MenuScreen` gère les pages du menu, `GameScreen` l’affichage, les interactions, l’état de l’écran, les animations, la pause et la coordination avec le réseau.
- **Réseau client/serveur/protocole** : `NetClient` assure la connexion et les échanges côté client ; `GameServer` gère les clients, le lobby, les actions, les sauvegardes et les reconnexions ; `Protocol` encode/décode les lignes de messages ; `Socket` crée le socket d’écoute et nettoie les noms.
- **Plateau** : `Board` représente une grille linéaire de cases et fournit les accès aux cellules et aux possessions.
- **Règles** : les fonctions pures de `Rules_*` testent placement, géométrie, connexité, dégâts et déplacement des bases.
- **Logique de partie** : `Game` orchestre phases, tours, PV, éliminations, gagnant et sérialisation des sauvegardes.
- **Processus serveur** : `ServerProcess` lance et arrête l’exécutable serveur compagnon ; `Server.cpp` en constitue le point d’entrée.

## Structure des fichiers fournis

Les sources reçues apparaissent à plat dans le dossier fourni. Le schéma ci-dessous est un regroupement fonctionnel et non une arborescence réelle de build :

```text
.
├── main.cpp
├── MenuScreen.h / MenuScreen.cpp
├── GameScreen.h / GameScreen.cpp
│   ├── GameScreen_Input.cpp
│   ├── GameScreen_Draw.cpp
│   ├── GameScreen_UI.cpp
│   ├── GameScreen_Update.cpp
│   └── GameScreen_Internal.h
├── Board.h / Board.cpp
├── Types.h
├── Game.h / Game.cpp
│   ├── Game_Internal.h
│   ├── Game_Turn.cpp
│   ├── Game_Legal.cpp
│   └── Game_Save.cpp
├── Rules.h / Rules_Internal.h
│   ├── Rules_Geometry.cpp
│   ├── Rules_Placement.cpp
│   ├── Rules_Flood.cpp
│   └── Rules_Relocation.cpp
├── Client.h / Client.cpp
├── NetClient.h / NetClient.cpp
├── Protocol.h / Protocol.cpp
├── GameServer.h / GameServer.cpp
├── Socket.h / Socket.cpp
├── ServerConfig.h
├── ServerProcess.h / ServerProcess.cpp
└── Server.cpp
```

## Dépendances détectées

- **SDL 3** (`<SDL3/SDL.h>`) : initialisation vidéo, fenêtres, événements, rendu et temporisation.
- **Sockets TCP et interfaces système** : le code réseau inclut notamment `sys/socket.h`, `netinet/in.h`, `arpa/inet.h`, `poll.h`, `fcntl.h` et `unistd.h`. `ServerProcess` contient également des branches système spécifiques Windows (`windows.h`) et POSIX.
- **Bibliothèque standard C++** : conteneurs, chaînes, flux, threads, atomiques, `std::optional`, `std::from_chars`, etc. Les sources emploient des fonctionnalités C++17.

Aucun fichier de build (CMake, Makefile ou équivalent) n’est présent dans les sources fournies. **La commande de compilation et les étapes d’installation de SDL 3 sont donc À compléter.**

## Compilation et lancement

**À compléter :** aucune configuration de compilation ni commande de build ne peut être déduite des fichiers fournis.

Une fois les exécutables construits, le code indique les conventions de lancement suivantes :

- L’application principale initialise SDL 3, affiche le menu et peut recevoir les arguments `largeur hauteur` ; chacun doit être un entier entre 15 et 100. Usage imprimé par le programme : `application [largeur hauteur]`.
- Pour héberger, l’application tente de démarrer à côté de son propre exécutable un programme nommé `nervous_server` (ou `nervous_server.exe` sous Windows), puis tente une connexion à `127.0.0.1:5000`.
- L’entrée du serveur accepte les arguments `[port] [largeur] [hauteur] [LOAD]` ; ses valeurs par défaut dans `Server.cpp` sont respectivement `5000`, `20` et `20`. L’argument `LOAD` demande le chargement de `save.txt`.
- L’interface du client utilise actuellement l’adresse locale `127.0.0.1` et le port `5000` pour ses connexions ; aucune saisie d’adresse d’hôte distant n’est visible dans le menu fourni.

Ces indications décrivent les arguments et chemins visibles dans le code, et ne constituent pas une procédure de compilation validée.

## Protocole réseau (résumé)

Les échanges applicatifs sont des lignes de texte terminées par `\n`. Les lignes envoyées par le client comprennent les actions de jeu et les commandes de session :

- Actions : `BASE x y` (placer une base), `SQUARE x y` (poser un carré), `RELOCATE x y` (déplacer une base), `END` (terminer le tour).
- Session : `NAME nom` (s’identifier), `START_GAME` (demande de lancement envoyée par l’hôte), `SAVE` (demander la sauvegarde à l’hôte), `LEAVE_HOST` (signaler le départ de l’hôte).

Messages serveur principaux :

- `WELCOME siège largeur hauteur [reprise hôte]`, `LOBBY ...`, `START nombre_de_joueurs` et `SNAPSHOT ...` (état complet : dimensions, phase, sièges actifs, PV et cellules).
- `ACTION siège action`, `REJECT code`, `SAVED`, `PLAYER_LEFT siège`, `PLAYER_RETURNED siège` et `HOST_LEFT`.

Les actions valides sont appliquées par le serveur et rediffusées aux clients. À la reconnexion, le serveur renvoie un `WELCOME` puis un `SNAPSHOT`. Les messages sont définis et encodés dans `Protocol.cpp` ; le transport utilise des sockets TCP.

## Format de sauvegarde

Le fichier texte `save.txt` est écrit avec l’en-tête `NERVOUS_SAVE 3`. Le format courant comprend, dans cet ordre :

```text
NERVOUS_SAVE 3
mode <entier>
size <largeur> <hauteur>
players <nombre>
names <4 noms entre guillemets>
phase <entier>
current <entier>
relocating <entier>
hp <4 valeurs>
placed <entier>
winner <entier ou -1>
cells
<valeurs numériques des cases, lignes successives de la grille>
```

Les valeurs des cellules correspondent à l’énumération `Cell` de `Types.h` (de `Empty` à `Base4`). Le chargeur accepte les versions 1 à 3 et effectue des contrôles de cohérence sur les dimensions, phases, points de vie, bases et cellules. Le champ `mode` est stocké comme valeur entière de `GameMode`. En partie locale, la sauvegarde est écrite par l’application ; en ligne, l’hôte la demande au serveur, qui écrit dans son propre `save.txt`.

## Éléments À compléter

- Configuration et commande de compilation ; procédure d’installation/configuration de SDL 3.
- Confirmation de l’organisation de répertoires de développement : les sources sont fournies à plat, tandis que `GameScreen.h` référence aussi `../reseau/NetClient.h` et `../reseau/Protocol.h`.
