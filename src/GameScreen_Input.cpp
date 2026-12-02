#include "GameScreen_Internal.h"

namespace ng
{

    void GameScreen::run()
    {
        while (running_ && !wantsMenu_)
        {
            SDL_Event e;
            while (SDL_PollEvent(&e))
                handleEvent(e);

            if (paused_)
            {
                render();
                SDL_Delay(16);
                continue;
            }

            if (online() && connectionLost_ && !game_.isOver())
                tryReconnect();
            else
                pollNetwork();

            if (isComputerTurn())
                playComputerTurn();
            updateAnimations();
            render();
            SDL_Delay(16);
        }
        if (aiThread_.joinable())
            aiThread_.join();
    }

    void GameScreen::handleEvent(const SDL_Event &e)
    {
        switch (e.type)
        {
        case SDL_EVENT_QUIT:
            running_ = false;
            break;
        case SDL_EVENT_WINDOW_RESIZED:
            clampView();
            hasCachedHover_ = false;
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            panning_ = false;
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (e.button.button == SDL_BUTTON_MIDDLE && !paused_)
            {
                panning_ = true;
                panLastX_ = e.button.x;
                panLastY_ = e.button.y;
                break;
            }
            if (e.button.button != SDL_BUTTON_LEFT)
                break;
            if (paused_)
                handlePauseClick(e.button.x, e.button.y);
            else
                handleClick(e.button.x, e.button.y);
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (e.button.button == SDL_BUTTON_MIDDLE)
                panning_ = false;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (panning_ && !paused_)
            {
                const float dx = e.motion.x - panLastX_;
                const float dy = e.motion.y - panLastY_;
                panView(dx, dy);
                panLastX_ = e.motion.x;
                panLastY_ = e.motion.y;
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            if (!paused_)
            {
                float mx = e.wheel.mouse_x, my = e.wheel.mouse_y;
                // Zoom reste ancré au curseur sur la portion carte uniquement.
                if (my >= kHudHeight)
                {
                    const int oldSize = cellSize_;
                    const float worldX = (mx - viewX_) / oldSize;
                    const float worldY = (my - kHudHeight - viewY_) / oldSize;
                    const float wheel = e.wheel.y;
                    const int nextSize = std::clamp(static_cast<int>(std::lround(
                                                        oldSize * std::pow(1.15f, wheel))),
                                                    4, 64);
                    if (nextSize != oldSize)
                    {
                        cellSize_ = nextSize;
                        viewX_ = mx - worldX * cellSize_;
                        viewY_ = my - kHudHeight - worldY * cellSize_;
                        clampView();
                        hasCachedHover_ = false;
                    }
                }
            }
            break;
        case SDL_EVENT_KEY_DOWN:
            if (e.key.key == SDLK_ESCAPE)
            {
                paused_ = !paused_;
                panning_ = false;
                pauseHover_ = -1;
                break;
            }
            if (paused_)
                break;
            if (e.key.key == SDLK_HOME || e.key.key == SDLK_0)
            {
                resetView();
                hasCachedHover_ = false;
                break;
            }
            if (e.key.key == SDLK_LEFT || e.key.key == SDLK_A)
                panView(48.f, 0.f);
            else if (e.key.key == SDLK_RIGHT || e.key.key == SDLK_D)
                panView(-48.f, 0.f);
            else if (e.key.key == SDLK_UP || e.key.key == SDLK_W)
                panView(0.f, 48.f);
            else if (e.key.key == SDLK_DOWN || e.key.key == SDLK_S)
                panView(0.f, -48.f);
            else if (e.key.key == SDLK_SPACE || e.key.key == SDLK_RETURN)
            {
                if (online())
                    pollNetwork();
                if (canAct())
                {
                    if (online())
                        sendEndTurn();
                    else
                        afterStateChange(game_.endTurn());
                }
            }
            break;
        default:
            break;
        }
    }

    bool GameScreen::pixelToCell(float mx, float my, Pos *out) const
    {
        // Inverse exacte de cellScreenX/Y : grille seule, HUD hors transformation.
        if (my < kHudHeight || cellSize_ <= 0)
            return false;
        const int x = static_cast<int>(std::floor((mx - viewX_) / cellSize_));
        const int y = static_cast<int>(std::floor((my - kHudHeight - viewY_) / cellSize_));
        if (x < 0 || y < 0 || x >= game_.board().width() || y >= game_.board().height())
            return false;
        *out = Pos{x, y};
        return true;
    }

    void GameScreen::handleClick(float mx, float my)
    {
        const Uint64 t = SDL_GetPerformanceCounter();
        if (SDL_GetTicks() - startTicks_ < 250)
            return;

        // Etat reseau a jour avant de decider : evite le "double clic" du joueur 2
        // quand le START arrive juste avant le clic.
        if (online())
            pollNetwork();

        if (game_.isOver() || isComputerTurn())
            return;
        if (!canAct())
            return;

        Pos p;
        if (!pixelToCell(mx, my, &p))
            return;

        const Phase ph = game_.phase();
        const bool isBase = ph == Phase::PlaceBaseP1 || ph == Phase::PlaceBaseP2 ||
                            ph == Phase::RelocateBase;
        if (isBase)
        {
            // Résoudre une cellule cliquée en coin haut-gauche légal parmi les quatre
            // ancrages adjacents (notamment près des bords droit/bas).
            ensureHighlightCache();
            Pos topLeft;
            if (cachedBaseTopLeftForCell(p, &topLeft))
                p = topLeft;
        }

        if (online())
        {
            sendClick(p);
            return;
        } // le serveur renvoie ACTION

        Result r = Result::WrongPhase;
        switch (game_.phase())
        {
        case Phase::PlaceBaseP1:
        case Phase::PlaceBaseP2:
            r = game_.placeBase(p);
            break;
        case Phase::PlaySquares:
            r = game_.placeSquare(p);
            break;
        case Phase::RelocateBase:
            // Validation autoritaire au clic : une seule simulation/flood exact.
            r = game_.relocateBase(p);
            break;
        case Phase::GameOver:
            return;
        }
        afterStateChange(r);
    }

} // namespace ng
