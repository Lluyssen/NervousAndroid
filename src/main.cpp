#include <SDL3/SDL.h>
#include <memory>
#include <charconv>
#include <cstring>
#include <system_error>
#include "MenuScreen.h"
#include "GameScreen.h"
#include "../core/Game.h"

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
            SDL_Log("Les dimensions doivent etre des entiers entre %d et %d.",
                    ng::rules::kMinGrid, ng::rules::kMaxGrid);
            return 2;
        }
    }

    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        SDL_Log("SDL_Init: %s", SDL_GetError());
        return 1;
    }

    while (true)
    {
        ng::GameMode mode;
        bool load = false;
        int menuW = gridWidth;
        int menuH = gridHeight;
        {
            ng::MenuScreen menu;
            if (!menu.init())
                break;
            mode = menu.run();
            load = menu.wantsLoad();  // a lire avant la destruction du menu
            menuW = menu.gridWidth(); // taille saisie dans le menu
            menuH = menu.gridHeight();
        } // le menu est detruit ici : sa fenetre se ferme avant celle du jeu

        if (mode == ng::GameMode::None)
            break; // quitter

        std::unique_ptr<ng::GameScreen> game;

        if (load)
        {
            // "Charger" : 1 contre 1 ou Heberger. Le mode choisi dans le menu
            // (mode) fait foi ; le mode stocke dans la sauvegarde est ignore.
            int savedMode = 0;
            auto loaded = ng::Game::loadFromFile("save.txt", &savedMode);
            if (!loaded)
            {
                SDL_Log("Chargement impossible");
                continue; // retour au menu
            }
            game = std::make_unique<ng::GameScreen>(std::move(*loaded), mode);
        }
        else
        {
            game = std::make_unique<ng::GameScreen>(menuW, menuH);
            game->setMode(mode);
            SDL_Log("main: partie creee avec %d x %d", menuW, menuH);
        }

        // Reseau : Host et Join passent tous deux par connectOnline.
        if (mode == ng::GameMode::Host || mode == ng::GameMode::Join)
        {
            if (!game->connectOnline("127.0.0.1", 5000))
            {
                SDL_Log("Connexion au serveur impossible");
                continue; // retour au menu
            }
        }

        if (!game->init())
            break;
        game->run();
        SDL_Log("retour du jeu, mode suivant...");
        // "Retour Menu" depuis la pause : on reboucle. Sinon on quitte.
        if (!game->wantsMenu())
            break;
    }

    SDL_Quit();
    return 0;
}