# Nervous : build Windows

Version Windows du jeu : même code, mêmes règles, même rendu SDL3. Le jeu se compose de deux exécutables autonomes, sans DLL à installer.

| Fichier | Rôle |
|---|---|
| `nervous_game.exe` | Le jeu (fenêtre SDL3) : à lancer par double-clic |
| `nervous_server.exe` | Serveur de partie en ligne, lancé automatiquement par le jeu en mode « Héberger » |

## Télécharger l'exe (utilisateur final)

- **Dernière build de la branche** : onglet [Actions](https://github.com/Lluyssen/NervousAndroid/actions/workflows/build-windows.yml) → dernier run vert sur `windows-port` → artefact `Nervous-windows-x64` (ZIP).
- **Version publiée** : onglet [Releases](https://github.com/Lluyssen/NervousAndroid/releases) → `Nervous-windows-x64.zip` (créé à chaque tag `v*`).

Ensuite :
1. Extraire le ZIP dans un dossier (n'importe où, sans droits administrateur).
2. Double-cliquer sur `nervous_game.exe`.
3. Garder `nervous_server.exe` dans le même dossier : sans lui, « Héberger » échoue.

La sauvegarde est écrite dans `%APPDATA%\NervousGame\save.txt` (taper `%APPDATA%` dans l'explorateur pour y accéder). Le format est identique à celui des versions Linux et Android, donc le fichier peut être copié d'une plateforme à l'autre.

Pour jouer en ligne, le pare-feu Windows demande d'autoriser `nervous_server.exe` au premier « Héberger ». L'autorisation est nécessaire pour que d'autres machines puissent se connecter (port TCP 5000).

## Build local (développeur)

Prérequis :
- Windows 10/11 x64
- Visual Studio 2022 ou Build Tools 2022, charge de travail « Développement Desktop en C++ »
- CMake ≥ 3.16 : `winget install --id Kitware.CMake -e`, puis rouvrir le terminal. À défaut, le script utilise le CMake fourni avec Visual Studio (composant « Outils CMake C++ pour Windows »).
- Accès Internet au premier build : CMake télécharge SDL3

Les versions figées sont listées dans [`requirements-build.txt`](requirements-build.txt). SDL3 utilise le commit du sous-module `SDL`, et le SHA-256 de l'archive est vérifié.

Commandes :

```bat
build_windows.bat
```

Depuis PowerShell, préfixer par `.\` : `.\build_windows.bat`.

ou

```powershell
powershell -ExecutionPolicy Bypass -File build_windows.ps1 -Config Release
```

Équivalent manuel :

```powershell
cmake -S . -B build-windows -A x64 -DNERVOUS_FETCH_SDL3=ON
cmake --build build-windows --config Release --parallel
```

### Structure de sortie

```
dist/
├── Nervous-windows-x64/
│   ├── nervous_game.exe
│   ├── nervous_server.exe
│   ├── README.md
│   └── LISEZMOI.txt
└── Nervous-windows-x64.zip
```

`build-windows/`, `dist/` et les binaires sont ignorés par git.

## CI GitHub Actions

Le workflow [`.github/workflows/build-windows.yml`](.github/workflows/build-windows.yml) se déclenche :
- à chaque push sur `windows-port` ;
- sur les pull requests ;
- manuellement (`workflow_dispatch`).

Il compile sur `windows-latest`, vérifie que le bundle ne dépend d'aucune DLL non système et lance un smoke test : le serveur doit accepter une connexion TCP, puis le jeu est démarré. Il publie ensuite l'artefact.

Pour publier une release :

```bash
git tag v0.1.0
git push origin v0.1.0
```

## Différences avec Linux/Android

| Point | Linux/Android | Windows |
|---|---|---|
| Sauvegarde | `save.txt` dans le dossier courant | `%APPDATA%\NervousGame\save.txt` |
| SDL3 | installée sur le système (`find_package`) | compilée et liée en statique |
| Console | terminal | aucune (application fenêtrée) |
| Sockets | POSIX | Winsock 2 (via `reseau/NetCompat.h`) |
| Tests `lobby_tests` | compilés (`ctest`) | non compilés (utilisent `fork`/`waitpid`) |

Le gameplay, le rendu, les contrôles et le protocole réseau ne changent pas.

## Dépannage

- **SmartScreen « Windows a protégé votre ordinateur »** : l'exe n'est pas signé. Cliquer sur « Informations complémentaires » puis « Exécuter quand même ». Pour supprimer l'alerte, il faut un certificat de signature de code.
- **Antivirus (faux positif)** : c'est fréquent pour les exe non signés et récents. Ajouter une exclusion ou signaler le faux positif à l'éditeur.
- **« Impossible de lancer nervous_server » / « Connexion au serveur impossible »** : vérifier que `nervous_server.exe` est à côté de `nervous_game.exe`, que le port 5000 est libre et que le pare-feu l'autorise.
- **DLL manquante (SDL3.dll, VCRUNTIME140.dll)** : cela ne doit pas arriver, puisque les deux sont liés en statique. Si c'est le cas, l'exe ne vient pas de ce build.
- **Affichage flou ou mal dimensionné (écran haute résolution)** : c'est SDL3 qui gère le DPI. Le rendu peut différer légèrement de Linux selon la mise à l'échelle Windows (125 %, 150 %).
- **Écran noir ou pas de fenêtre** : mettre à jour le pilote graphique. SDL3 choisit Direct3D, OpenGL ou un rendu logiciel selon ce qui est disponible.
- **Logs** : l'exe n'a pas de console. Pour voir les messages `SDL_Log`, lancer `nervous_game.exe` depuis `cmd` n'affiche rien non plus. Il faut un débogueur ou DebugView.

## Options de distribution

- **ZIP portable** : c'est ce que produit déjà le build. Rien à installer.
- **Installeur (optionnel, pas encore fait)** : un script Inno Setup ou NSIS peut copier les deux exe dans `Program Files` et créer un raccourci. C'est compatible, puisque la sauvegarde est dans `%APPDATA%`.
