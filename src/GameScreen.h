#pragma once
#include <SDL3/SDL.h>
#include <atomic>
#include <random>
#include <string>
#include <thread>
#include <memory>
#include <vector>
#include "Game.h"
#include "MenuScreen.h"
#include "MctsAi.h"
#include "../reseau/NetClient.h"
#include "../reseau/Protocol.h"

namespace ng
{

    class GameScreen
    {
    public:
        GameScreen(int width, int height);
        GameScreen(Game loaded, GameMode mode); // reprise d'une partie sauvegardee
        ~GameScreen();

        GameScreen(const GameScreen &) = delete;
        GameScreen &operator=(const GameScreen &) = delete;

        bool init();
        void run();
        void setMode(GameMode m);
        bool connectOnline(const std::string &host, int port, const std::string &name = "Player");
        bool startOnlineGame();
        bool wantsMenu() const { return wantsMenu_; }
        const std::string &menuNotice() const { return menuNotice_; }

    private:
        enum class AiLevel
        {
            Easy,
            Hard
        };

        //  Etat general

        GameMode mode_ = GameMode::LocalOneVsOne;
        AiLevel aiLevel_ = AiLevel::Easy;
        Uint64 startTicks_ = 0;
        bool highlightCacheDirty_ = true;

        //  Reseau
        std::unique_ptr<net::NetClient> net_;
        Player myPlayer_ = Player::One;
        bool gameStarted_ = false; // faux tant que START n'est pas recu
        bool opponentLeft_ = false;
        bool lobbyMode_ = false, isHost_ = false, lobbyRejected_ = false;
        int onlinePlayers_ = 2;
        std::vector<net::LobbyEntry> lobbyEntries_;
        std::string playerName_;
        std::string playerNames_[4]; // Noms reseau associes aux sieges serveur
        std::string lobbyError_;
        bool connectionLost_ = false;

        // En ligne = une connexion reseau existe (modes Host et Join).
        // Apres un echec de connexion, net_ est remis a zero : online() devient faux.
        bool online() const { return net_ != nullptr; }
        bool canAct() const;
        void pollNetwork();
        void sendClick(Pos p);
        void sendEndTurn();

        bool vsComputer() const
        {
            return mode_ == GameMode::VsComputerEasy ||
                   mode_ == GameMode::VsComputerHard;
        }

        //  Helpers d'etat (point unique de verite)
        Player currentActor() const;     // joueur qui doit agir (gere RelocateBase)
        bool isComputerTurn() const;     // vrai si c'est a l'ordinateur de jouer
        void afterStateChange(Result r); // message + invalidation du cache visuel

        //  IA
        std::mt19937 rng_{std::random_device{}()};
        MctsAi mcts_;                      // IA experte (Monte-Carlo Tree Search)
        std::thread aiThread_;             // reflexion en arriere-plan
        std::atomic<bool> aiBusy_{false};  // reflexion en cours
        std::atomic<bool> aiReady_{false}; // coup pret a etre applique
        Move aiMove_;                      // resultat du MCTS (ecrit avant aiReady_)
        Uint64 lastEasyMoveTicks_ = 0;     // delai visuel pour l'IA facile

        void playComputerTurn();
        void startAiThinking();
        void applyAiMove();
        void fallbackAiMove(); // coup legal aleatoire (IA facile / secours)

        // Caches visuels : recalcules uniquement apres un changement d'etat,         // a partir des fonctions du core (source unique de verite).
        void invalidateHighlightCache();
        void rebuildHighlightCache();
        void ensureHighlightCache();
        bool cachedBaseTopLeftForCell(Pos cell, Pos *topLeft) const;

        //  Evenements / rendu
        void handleEvent(const SDL_Event &e);
        void handleClick(float mx, float my);
        void render();

        void drawGrid();
        void drawHighlights();
        void drawHud();
        void drawLobby();
        void handleLobbyClick(float mx, float my);

        bool pixelToCell(float mx, float my, Pos *out) const;
        void visibleCellBounds(int *x0, int *y0, int *x1, int *y1) const;
        void clampView();
        void resetView();
        void panView(float dx, float dy);
        float cellScreenX(int x) const;
        float cellScreenY(int y) const;
        void setMessage(const std::string &m) { message_ = m; }

        void syncHp();

        Game game_;
        SDL_Window *window_ = nullptr;
        SDL_Renderer *renderer_ = nullptr;

        int cellSize_ = 24; // taille actuelle d'une cellule en pixels (zoom)
        float viewX_ = 0.f; // origine carte X, en pixels écran
        float viewY_ = 0.f; // origine carte Y, relative au bas du HUD
        bool panning_ = false;
        float panLastX_ = 0.f, panLastY_ = 0.f;

        // Masques du rendu, recalcules uniquement apres changement d'etat.
        std::vector<unsigned char> highlightLegal_;     // ancrage ou case jouable
        std::vector<unsigned char> highlightForbidden_; // ancrage interdit par distance
        bool hasCachedHover_ = false;
        Pos cachedMouseCell_{-1, -1};
        Pos cachedHover_{-1, -1}; // resultat resolu (coin base ou case carree)
        bool cachedHoverLegal_ = false;
        bool running_ = true;
        std::string message_;

        //  Interface moderne
        int maxHp_ = 1; // PV max, lu a l'init
        Uint64 lastTicks_ = 0;
        float time_ = 0.f; // temps cumule pour les pulsations

        // Annonce d'elimination
        int prevAlive_[4] = {1, 1, 1, 1}; // etat vu a la frame precedente
        Uint64 eliminationUntil_ = 0;     // fin d'affichage de l'annonce
        Player eliminatedPlayer_ = Player::One;
        void checkEliminations();
        void drawEliminationBanner();

        float lostFlash_[4] = {0.f, 0.f, 0.f, 0.f}; // flash rouge au PV perdu
        int prevHp_[4] = {-1, -1, -1, -1};          // PV vus a la frame precedente

        void drawRoundedRect(float x, float y, float w, float h, float radius);
        void drawText(float x, float y, const std::string &s, float scale);
        void drawPlayerCard(Player pl, float x, float y, float w, float h);
        void drawStatusBar(float w);
        void drawGameOver();
        void updateAnimations();
        std::string playerName(Player pl) const;
        void drawMessageToast();

        //  Reconnexion reseau
        std::string host_;
        int port_ = 0;
        Uint64 nextRetryTicks_ = 0;
        int retryCount_ = 0;
        bool replaying_ = false;
        void tryReconnect();

        //  Reprise de partie + pause
        bool resumed_ = false; // partie chargee depuis une sauvegarde
        bool paused_ = false;
        bool wantsMenu_ = false; // lu par main.cpp pour revenir au menu
        int pauseHover_ = -1;
        Uint64 savedMsgUntil_ = 0; // expiration du statut de sauvegarde visible en pause
        std::string saveStatus_;
        std::string menuNotice_;
        bool savePending_ = false;

        struct PauseButton
        {
            float x, y, w, h;
            const char *label;
        };
        PauseButton pauseButton(int i) const; // 0 = Retour jeu, 1 = Sauvegarder, 2 = Retour menu
        int pauseButtonAt(float mx, float my) const;
        void drawPauseMenu();
        void handlePauseClick(float mx, float my);
    };

} // namespace ng