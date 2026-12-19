#include <SDL3/SDL.h>
#include <memory>
#include <charconv>
#include <cstring>
#include <system_error>
#include "MenuScreen.h"
#include "GameScreen.h"
#include "Game.h"
#include "SavePath.h"
#include "ServerProcess.h"

int main(int argc, char **argv)
{
    int gridWidth = 20;
    int gridHeight = 20;
    if (argc != 1 && argc != 3)
    {
        SDL_Log("Usage: %s [largeur hauteur] (15..100)", argv[0]);
        return 2;
    }
    if (argc == 3)
    {
        auto parseDimension = [](const char *text, int &value)
        {
            const char *end = text + std::strlen(text);
            const auto result = std::from_chars(text, end, value);
            return result.ec == std::errc{} && result.ptr == end;
        };
        if (!parseDimension(argv[1], gridWidth) ||
            !parseDimension(argv[2], gridHeight) ||
            gridWidth < ng::rules::kMinGrid || gridWidth > ng::rules::kMaxGrid ||
            gridHeight < ng::rules::kMinGrid || gridHeight > ng::rules::kMaxGrid)
        {
            SDL_Log("Les dimensions doivent etre des entiers entre %d et %d.", ng::rules::kMinGrid, ng::rules::kMaxGrid);
            return 2;
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        SDL_Log("SDL_Init: %s", SDL_GetError());
        return 1;
    }

    ServerProcess server;
    std::string menuNotice;
    while (true)
    {
        ng::GameMode mode;
        bool load = false;
        int menuW = gridWidth;
        int menuH = gridHeight;
        std::string playerName = "Player";
        {
            ng::MenuScreen menu;
            menu.setNotice(menuNotice);
            menuNotice.clear();
            if (!menu.init())
                break;
            mode = menu.run();
            load = menu.wantsLoad();  // a lire avant la destruction du menu
            menuW = menu.gridWidth(); // taille saisie dans le menu
            menuH = menu.gridHeight();
            playerName = menu.playerName();
        } // le menu est detruit ici : sa fenetre se ferme avant celle du jeu

        if (mode == ng::GameMode::None)
            break; // quitter

        std::unique_ptr<ng::GameScreen> game;
        int serverW = menuW, serverH = menuH;

        if (load)
        {
            // "Charger" : 1 contre 1 ou Heberger. Le mode choisi dans le menu
            auto loaded = ng::Game::loadFromFile(ng::savePath());
            if (!loaded)
            {
                SDL_Log("Chargement impossible");
                continue; // retour au menu
            }
            serverW = loaded->board().width();
            serverH = loaded->board().height();
            game = std::make_unique<ng::GameScreen>(std::move(*loaded), mode);
        }
        else
        {
            game = std::make_unique<ng::GameScreen>(menuW, menuH);
            game->setMode(mode);
            SDL_Log("main: partie creee avec %d x %d", menuW, menuH);
        }

        // Reseau : l'hote lance d'abord le serveur local, puis se connecte.
        if (mode == ng::GameMode::Host || mode == ng::GameMode::Join)
        {
            if (mode == ng::GameMode::Host)
            {
                server.stop(); // ferme une instance precedente eventuelle
                if (!server.start(5000, serverW, serverH, load))
                    SDL_Log("Impossible de lancer nervous_server");
            }

            bool connected = false;
            const Uint64 t0 = SDL_GetTicks();
            while (!connected && SDL_GetTicks() - t0 < 3000)
            {
                connected = game->connectOnline("127.0.0.1", 5000, playerName);
                if (!connected)
                    SDL_Delay(200); // le serveur n'est pas encore pret
            }
            if (!connected)
            {
                SDL_Log("Connexion au serveur impossible");
                server.stop();
                continue; // retour au menu
            }
        }

        if (!game->init())
            break;
        game->run();
        menuNotice = game->menuNotice();
        SDL_Log("retour du jeu, mode suivant...");
        // "Retour menu" quitte la partie active puis reboucle sur le menu principal.
        if (!game->wantsMenu())
            break;
        server.stop();
    }

    SDL_Quit();
    return 0;
}