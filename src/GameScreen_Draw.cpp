#include "GameScreen_Internal.h"

namespace ng
{

    void GameScreen::drawRoundedRect(float x, float y, float w, float h, float radius)
    {
        radius = std::min(radius, std::min(w, h) * 0.5f);
        if (radius < 1.f)
        {
            SDL_FRect r{x, y, w, h};
            SDL_RenderFillRect(renderer_, &r);
            return;
        }
        SDL_FRect mid{x, y + radius, w, h - 2 * radius};
        SDL_RenderFillRect(renderer_, &mid);

        const int rr = static_cast<int>(radius);
        for (int i = 0; i < rr; ++i)
        {
            const float dy = radius - i - 0.5f;
            const float dx = radius - std::sqrt(std::max(0.f, radius * radius - dy * dy));
            SDL_FRect top{x + dx, y + i, w - 2 * dx, 1.f};
            SDL_FRect bot{x + dx, y + h - 1 - i, w - 2 * dx, 1.f};
            SDL_RenderFillRect(renderer_, &top);
            SDL_RenderFillRect(renderer_, &bot);
        }
    }

    void GameScreen::drawText(float x, float y, const std::string &s, float scale)
    {
        SDL_SetRenderScale(renderer_, scale, scale);
        SDL_RenderDebugText(renderer_, x / scale, y / scale, s.c_str());
        SDL_SetRenderScale(renderer_, 1.f, 1.f);
    }

    void GameScreen::updateAnimations()
    {
        const Uint64 now = SDL_GetTicks();
        const float dt = static_cast<float>(now - lastTicks_) / 1000.f;
        lastTicks_ = now;
        time_ += dt;

        for (int i = 0; i < 2; ++i)
        {
            const Player pl = (i == 0) ? Player::One : Player::Two;
            const int hp = game_.hp(pl);
            if (prevHp_[i] >= 0 && hp < prevHp_[i])
                lostFlash_[i] = 1.f;
            prevHp_[i] = hp;
            lostFlash_[i] = std::max(0.f, lostFlash_[i] - dt / 0.6f);
        }
    }

    void GameScreen::drawGrid()
    {
        const Board &b = game_.board();
        int x0, y0, x1, y1;
        visibleCellBounds(&x0, &y0, &x1, &y1);
        const int gap = (cellSize_ >= 12) ? 1 : 0;
        const int rad = (cellSize_ >= 16) ? 3 : 0;

        const int ox = static_cast<int>(std::lround(viewX_));
        const int oy = static_cast<int>(std::lround(kHudHeight + viewY_));

        for (int y = y0; y < y1; ++y)
        {
            for (int x = x0; x < x1; ++x)
            {
                const int px = ox + x * cellSize_;
                const int py = oy + y * cellSize_;
                const int sz = cellSize_ - gap;
                const Cell c = b.get(Pos{x, y});
                if (c == squareOf(Player::One))
                    setColor(renderer_, kP1);
                else if (c == squareOf(Player::Two))
                    setColor(renderer_, kP2);
                else if (c == baseOf(Player::One))
                    setColor(renderer_, kP1Dark);
                else if (c == baseOf(Player::Two))
                    setColor(renderer_, kP2Dark);
                else
                    setColor(renderer_, kGridCell);
                drawRoundedRect(px, py, sz, sz, rad);

                if (c == baseOf(Player::One) || c == baseOf(Player::Two))
                {
                    setColor(renderer_, withAlpha(c == baseOf(Player::One) ? kP1 : kP2, 150));
                    const int m = std::max(1, cellSize_ * 18 / 100);
                    SDL_FRect r{static_cast<float>(px + m), static_cast<float>(py + m),
                                static_cast<float>(sz - 2 * m), static_cast<float>(sz - 2 * m)};
                    SDL_RenderFillRect(renderer_, &r);
                }
            }
        }
    }

    void GameScreen::drawHighlights()
    {
        if (game_.phase() == Phase::GameOver)
            return;
        if (!canAct())
            return;

        const Phase ph = game_.phase();
        const bool isBase = (ph == Phase::PlaceBaseP1 || ph == Phase::PlaceBaseP2 ||
                             ph == Phase::RelocateBase);
        const bool isSquare = (ph == Phase::PlaySquares);
        if (!isBase && !isSquare)
            return;

        const Board &b = game_.board();
        const int W = b.width(), H = b.height();
        ensureHighlightCache(); // recalcul seulement si le plateau a changé

        int x0, y0, x1, y1;
        visibleCellBounds(&x0, &y0, &x1, &y1);

        // 1) Zone interdite par distance : rouge, uniquement sur les ancrages
        //    trop proches de la base ennemie. Une base occupe 2x2 cases.
        if (isBase)
        {
            setColor(renderer_, kIllegal);
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x)
                {
                    if (!highlightForbidden_[static_cast<size_t>(y) * W + x])
                        continue;
                    SDL_FRect r{cellScreenX(x), cellScreenY(y),
                                cellSize_ * 2 - 1.f, cellSize_ * 2 - 1.f};
                    SDL_RenderFillRect(renderer_, &r);
                }
        }

        // 2) Marqueurs des positions légales (pose de carré).
        if (isSquare)
        {
            setColor(renderer_, kHint);
            const float radius = std::max(1.f, std::min(3.5f, cellSize_ * 0.15f));
            const int r = static_cast<int>(std::ceil(radius));
            for (int y = y0; y < y1; ++y)
                for (int x = x0; x < x1; ++x)
                {
                    if (!highlightLegal_[static_cast<size_t>(y) * W + x])
                        continue;
                    const float cx = cellScreenX(x) + cellSize_ * 0.5f;
                    const float cy = cellScreenY(y) + cellSize_ * 0.5f;
                    for (int dy = -r; dy <= r; ++dy)
                    {
                        const float inside = radius * radius - static_cast<float>(dy * dy);
                        if (inside < 0.f)
                            continue;
                        const float hw = std::sqrt(inside);
                        SDL_FRect dot{cx - hw, cy + dy, 2.f * hw + 1.f, 1.f};
                        SDL_RenderFillRect(renderer_, &dot);
                    }
                }
        }

        // 3) Survol.
        float mx, my;
        SDL_GetMouseState(&mx, &my);
        Pos hover;
        if (!pixelToCell(mx, my, &hover))
        {
            hasCachedHover_ = false;
            return;
        }

        if (!hasCachedHover_ || hover.x != cachedMouseCell_.x || hover.y != cachedMouseCell_.y)
        {
            cachedMouseCell_ = hover;
            cachedHover_ = hover;
            cachedHoverLegal_ = false;
            if (isBase)
            {
                Pos tl;
                cachedHoverLegal_ = cachedBaseTopLeftForCell(hover, &tl);
                if (cachedHoverLegal_)
                    cachedHover_ = tl;
            }
            else
            {
                cachedHoverLegal_ =
                    highlightLegal_[static_cast<size_t>(hover.y) * W + hover.x] != 0;
            }
            hasCachedHover_ = true;
        }

        const Rgba pc = playerColor(currentActor());
        if (isBase)
        {
            // Survol d'une base : vert si légal, rouge si l'ancrage résolu est
            // interdit par distance, rien sinon (refus pour accessibilité).
            const Pos tl = cachedHover_;
            const bool inGrid = b.inBounds(tl.x, tl.y);
            const bool forbidden = inGrid && highlightForbidden_[static_cast<size_t>(tl.y) * W + tl.x] != 0;
            SDL_FRect r{cellScreenX(tl.x), cellScreenY(tl.y),
                        cellSize_ * 2 - 1.f, cellSize_ * 2 - 1.f};
            if (cachedHoverLegal_ && inGrid)
            {
                setColor(renderer_, withAlpha(pc, 115));
                SDL_RenderFillRect(renderer_, &r);
                setColor(renderer_, Rgba{255, 255, 255, 120});
                SDL_RenderRect(renderer_, &r);
            }
            else if (forbidden)
            {
                setColor(renderer_, kIllegal);
                SDL_RenderFillRect(renderer_, &r);
            }
            return;
        }

        if (cachedHoverLegal_)
        {
            setColor(renderer_, withAlpha(pc, 180));
            SDL_FRect r{cellScreenX(hover.x) + 1.f, cellScreenY(hover.y) + 1.f,
                        cellSize_ - 2.f, cellSize_ - 2.f};
            SDL_RenderRect(renderer_, &r);
        }
    }

    void GameScreen::render()
    {
        setColor(renderer_, kBg);
        SDL_RenderClear(renderer_);
        int winW = 0, winH = 0;
        SDL_GetWindowSize(window_, &winW, &winH);
        SDL_Rect mapClip{0, static_cast<int>(kHudHeight), winW,
                         std::max(0, winH - static_cast<int>(kHudHeight))};
        SDL_SetRenderClipRect(renderer_, &mapClip);
        drawGrid();
        drawHighlights();
        SDL_SetRenderClipRect(renderer_, nullptr);
        drawHud();
        drawMessageToast();
        drawGameOver();
        if (paused_)
            drawPauseMenu();
        SDL_RenderPresent(renderer_);
    }

} // namespace ng