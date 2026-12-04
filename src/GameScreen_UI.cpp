#include "GameScreen_Internal.h"
#include <cstring>

namespace ng
{

    std::string GameScreen::playerName(Player pl) const
    {
        const int idx = static_cast<int>(pl);
        if (idx >= 0 && idx < kMaxPlayers && !playerNames_[idx].empty())
        {
            std::string name = playerNames_[idx];
            if (online() && pl == myPlayer_)
                name += " (vous)";
            return name;
        }
        if (vsComputer() && pl == Player::Two)
            return "Ordinateur";
        std::string name = "Joueur " + std::to_string(idx + 1);
        if (online() && pl == myPlayer_)
            name += " (vous)";
        return name;
    }

    void GameScreen::drawPlayerCard(Player pl, float x, float y, float w, float h)
    {
        const int idx = static_cast<int>(pl);
        const bool active = (currentActor() == pl) && !game_.isOver();
        const Rgba pc = playerColor(pl);

        const bool dead = game_.hp(pl) <= 0;
        if (dead)
            setColor(renderer_, Rgba{0, 0, 0, 140});
        else
            setColor(renderer_, kCard);

        drawRoundedRect(x, y, w, h, 9.f);

        if (active)
        {
            const float pulse = 0.6f + 0.4f * std::sin(time_ * 4.f);
            setColor(renderer_, withAlpha(pc, static_cast<Uint8>(120 + 100 * pulse)));
            SDL_FRect o{x, y, w, h};
            SDL_RenderRect(renderer_, &o);
        }

        const float pad = std::min(9.f, w * 0.04f);
        const float counterW = std::min(38.f, std::max(30.f, w * 0.14f));
        const float nameW = std::max(0.f, w * 0.43f - pad - 14.f);
        const float hpZoneW = std::max(0.f, w - 3.f * pad - nameW - counterW);
        const float gap = 3.f;
        float box = std::min(18.f, h - 16.f);
        const int total = std::max(1, maxHp_);
        if (static_cast<float>(total) * box + (static_cast<float>(total) - 1) * gap > hpZoneW)
            box = std::max(5.f, (hpZoneW - (static_cast<float>(total) - 1) * gap) / static_cast<float>(total));
        const float rowW = static_cast<float>(total) * box + (static_cast<float>(total) - 1) * gap;
        const float bx = x + pad + nameW + std::max(0.f, (hpZoneW - rowW) * 0.5f);
        const float by = y + (h - box) * 0.5f;

        setColor(renderer_, pc);
        drawRoundedRect(x + pad, y + (h - 10.f) * 0.5f, 10.f, 10.f, 5.f);
        setColor(renderer_, kText);
        const std::string label = playerName(pl);
        const float textScale = std::min(1.35f, std::max(0.75f, nameW / std::max(8.f, static_cast<float>(label.size()) * 8.f)));
        drawText(x + 14.f + pad, y + (h - 10.f * textScale) * 0.5f, label, textScale);

        const int hp = game_.hp(pl);
        for (int i = 0; i < total; ++i)
        {
            const float cx = bx + static_cast<float>(i) * (box + gap);
            if (i < hp)
            {
                setColor(renderer_, pc);
                drawRoundedRect(cx, by, box, box, 3.f);
                if (box > 8.f)
                {
                    setColor(renderer_, Rgba{255, 255, 255, 60});
                    drawRoundedRect(cx + 2.f, by + 2.f, box - 4.f, (box - 4.f) * 0.45f, 2.f);
                }
            }
            else
            {
                setColor(renderer_, Rgba{255, 255, 255, 18});
                drawRoundedRect(cx, by, box, box, 3.f);
                setColor(renderer_, Rgba{255, 255, 255, 45});
                SDL_FRect o{cx, by, box, box};
                SDL_RenderRect(renderer_, &o);
            }
        }

        // Flash rouge sur le PV qui vient de disparaître.
        if (idx >= 0 && idx < kMaxPlayers && lostFlash_[idx] > 0.f && hp >= 0 && hp < total)
        {
            const float cx = bx + static_cast<float>(hp) * (box + gap);
            setColor(renderer_, Rgba{255, 70, 70, static_cast<Uint8>(200 * lostFlash_[idx])});
            drawRoundedRect(cx, by, box, box, 3.f);
        }

        const std::string t = std::to_string(hp) + "/" + std::to_string(total);
        setColor(renderer_, kTextDim);
        const float counterScale = std::min(1.15f, counterW / std::max(8.f, static_cast<float>(t.size()) * 8.f));
        drawText(x + w - pad - counterW, y + (h - 10.f * counterScale) * 0.5f, t, counterScale);
    }

    void GameScreen::drawStatusBar(float w)
    {
        const float margin = kMargin;
        const Player cur = currentActor();
        const Rgba accent = game_.isOver() ? kGood : playerColor(cur);

        std::string phase;
        if (online() && connectionLost_)
            phase = "Connexion perdue";
        else if (online() && replaying_)
            phase = "Resynchronisation...";
        else if (online() && !gameStarted_)
            phase = "En attente d'un adversaire...";
        else if (online() && opponentLeft_)
            phase = "Adversaire deconnecte";
        else if (game_.isOver())
            phase = "Partie terminee";
        else
        {
            const bool computerTurn = isComputerTurn();
            switch (game_.phase())
            {
            case Phase::PlaceBaseP1:
            case Phase::PlaceBaseP2:
            case Phase::PlaceBaseP3:
            case Phase::PlaceBaseP4:
                phase = computerTurn ? "Place sa base" : "Placez votre base";
                break;
            case Phase::PlaySquares:
                phase = computerTurn ? "Reflechit..."
                                     : "Posez vos carres  -  Espace : fin de tour";
                break;
            case Phase::RelocateBase:
                phase = computerTurn ? "Deplace sa base" : "Deplacez votre base";
                break;
            default:
                break;
            }
            if (online())
                phase = (cur == myPlayer_ ? "A vous de jouer" : "Tour de l'adversaire") + std::string("  |  ") + phase;
            else
                phase = "Tour de " + playerName(cur) + "  |  " + phase;
        }

        const float textScale = 1.5f;
        const float textW = static_cast<float>(phase.size()) * 8.f * textScale;
        const float textH = 8.f * textScale;
        const float padX = 24.f;
        const float barW = std::min(w - 2 * margin, textW + 2 * padX);
        const float barX = (w - barW) * 0.5f;

        setColor(renderer_, kPanel);
        drawRoundedRect(barX, kStatusY, barW, kStatusH, 10.f);
        setColor(renderer_, accent);
        drawRoundedRect(barX, kStatusY, 6.f, kStatusH, 3.f);

        setColor(renderer_, kText);
        drawText(barX + (barW - textW) * 0.5f, kStatusY + (kStatusH - textH) * 0.5f, phase, textScale);
    }

    void GameScreen::drawHud()
    {
        int winW = 0, winH = 0;
        SDL_GetWindowSize(window_, &winW, &winH);
        const float w = static_cast<float>(winW);

        setColor(renderer_, kBg);
        SDL_FRect bg{0, 0, w, kHudHeight};
        SDL_RenderFillRect(renderer_, &bg);

        const float cardW = (w - 2.f * kMargin - kCardGap) * 0.5f;
        const int seats = std::clamp(game_.playerCount(), 2, kMaxPlayers);
        for (int i = 0; i < seats; ++i)
        {
            const float x = kMargin + static_cast<float>((i % 2)) * (cardW + kCardGap);
            const float y = kCardY + (static_cast<float>(i) / 2) * (kCardH + 4.f);
            drawPlayerCard(static_cast<Player>(i), x, y, cardW, kCardH);
        }
        drawStatusBar(w);
    }

    void GameScreen::drawLobby()
    {
        int winW = 0, winH = 0;
        SDL_GetWindowSize(window_, &winW, &winH);
        const float w = static_cast<float>(winW), h = static_cast<float>(winH);
        setColor(renderer_, kBg);
        SDL_RenderClear(renderer_);
        setColor(renderer_, kP1);
        drawRoundedRect(w * 0.5f - 26.f, 48.f, 20.f, 20.f, 6.f);
        setColor(renderer_, kP2);
        drawRoundedRect(w * 0.5f + 6.f, 48.f, 20.f, 20.f, 6.f);
        setColor(renderer_, kText);
        drawText((w - 240.f) * 0.5f, 88.f, "Lobby de partie", 3.f);
        setColor(renderer_, kTextDim);
        drawText((w - 240.f) * 0.5f, 132.f, "Joueurs (2 a 4)", 1.5f);

        for (int i = 0; i < 4; ++i)
        {
            const float y = 178.f + static_cast<float>(i) * 58.f;
            setColor(renderer_, i < static_cast<int>(lobbyEntries_.size()) ? kPanelHi : kPanel);
            drawRoundedRect(70.f, y, w - 140.f, 48.f, 10.f);
            if (i < static_cast<int>(lobbyEntries_.size()))
            {
                const auto &entry = lobbyEntries_[static_cast<size_t>(i)];
                const std::string label = std::to_string(entry.seat) + ". " + entry.name +
                                          (entry.host ? "  [HOTE]" : "");
                setColor(renderer_, kText);
                drawText(92.f, y + 16.f, label, 1.7f);
            }
            else
            {
                setColor(renderer_, kTextDim);
                drawText(92.f, y + 16.f, "En attente d'un joueur...", 1.5f);
            }
        }

        const bool canStart = online() && isHost_ && lobbyEntries_.size() >= 2 && !lobbyRejected_;
        setColor(renderer_, canStart ? kP1 : kPanelHi);
        drawRoundedRect((w - 260.f) * 0.5f, 430.f, 260.f, 56.f, 12.f);
        if (canStart)
        {
            setColor(renderer_, kText);
            SDL_FRect border{(w - 260.f) * 0.5f, 430.f, 260.f, 56.f};
            SDL_RenderRect(renderer_, &border);
        }
        setColor(renderer_, canStart ? kText : kTextDim);
        drawText((w - 120.f) * 0.5f, 451.f, "Lancer", 2.f);

        std::string hint = lobbyRejected_ ? lobbyError_ : (isHost_ ? "Vous etes l'hote" : "En attente du lancement par l'hote");
        if (lobbyEntries_.size() < 2)
            hint = "En attente d'au moins 2 joueurs";
        if (lobbyRejected_)
            hint = lobbyError_;
        const float hintW = static_cast<float>(hint.size()) * 8.f * 1.4f;
        setColor(renderer_, lobbyRejected_ ? kP2 : kTextDim);
        drawText(std::max(12.f, (w - hintW) * 0.5f), std::min(h - 28.f, 520.f), hint, 1.4f);
        SDL_RenderPresent(renderer_);
    }

    void GameScreen::handleLobbyClick(float mx, float my)
    {
        int winW = 0, winH = 0;
        SDL_GetWindowSize(window_, &winW, &winH);
        const float x = (static_cast<float>(winW) - 260.f) * 0.5f;
        if (my >= 430.f && my <= 486.f && mx >= x && mx <= x + 260.f)
        {
            if (online() && isHost_ && lobbyEntries_.size() >= 2 && !lobbyRejected_)
                startOnlineGame();
        }
    }

    void GameScreen::drawGameOver()
    {
        if (!game_.isOver())
            return;
        int winW = 0, winH = 0;
        SDL_GetWindowSize(window_, &winW, &winH);
        const float w = static_cast<float>(winW), h = static_cast<float>(winH);

        setColor(renderer_, Rgba{8, 9, 14, 200});
        SDL_FRect veil{0, 0, w, h};
        SDL_RenderFillRect(renderer_, &veil);

        if (!game_.winner().has_value())
            return;
        const Player win = *game_.winner();
        const Rgba col = playerColor(win);

        const float cw = std::min(w - 40.f, 460.f), ch = 190.f;
        const float cx = (w - cw) / 2.f, cy = (h - ch) / 2.f;

        const float pulse = 0.6f + 0.4f * std::sin(time_ * 3.f);
        setColor(renderer_, withAlpha(col, static_cast<Uint8>(50 + 60 * pulse)));
        drawRoundedRect(cx - 6, cy - 6, cw + 12, ch + 12, 22.f);
        setColor(renderer_, kPanel);
        drawRoundedRect(cx, cy, cw, ch, 16.f);
        setColor(renderer_, col);
        drawRoundedRect(cx, cy, cw, 8.f, 4.f);

        auto centered = [&](const std::string &s, float scale, float y, Rgba c)
        {
            const float tw = static_cast<float>(s.size()) * 8.f * scale;
            setColor(renderer_, c);
            drawText(cx + (cw - tw) * 0.5f, y, s, scale);
        };
        centered("VICTOIRE", 2.0f, cy + 34, kTextDim);
        centered(playerName(win) + " a gagne !", 3.0f, cy + 74, col);
        centered("Echap : quitter", 1.5f, cy + ch - 36, kTextDim);
    }

    void GameScreen::drawMessageToast()
    {
        if (message_.empty() || game_.isOver())
            return;
        int winW = 0;
        int winH = 0;
        SDL_GetWindowSize(window_, &winW, &winH);

        const float tw = static_cast<float>(message_.size()) * 8.f * 1.5f + 36.f;
        const float th = 30.f;
        const float tx = (static_cast<float>(winW) - tw) / 2.f;
        const float ty = static_cast<float>(winH) - th - 12.f;

        setColor(renderer_, Rgba{10, 12, 18, 225});
        drawRoundedRect(tx, ty, tw, th, 15.f);
        setColor(renderer_, withAlpha(playerColor(currentActor()), 200));
        drawRoundedRect(tx + 8, ty + th / 2 - 4, 8.f, 8.f, 4.f);
        setColor(renderer_, kText);
        drawText(tx + 24, ty + 9, message_, 1.5f);
    }

    GameScreen::PauseButton GameScreen::pauseButton(int i) const
    {
        int winW = 0;
        int winH = 0;
        SDL_GetWindowSize(window_, &winW, &winH);
        const float bw = std::min(300.f, static_cast<float>(winW) - 40.f), bh = 56.f, gap = 16.f;
        const float x = (static_cast<float>(winW) - bw) / 2.f;
        static const char *labels[3] = {"Retour jeu", "Sauvegarder", "Retour menu"};
        const float totalH = 3.f * bh + 2.f * gap;
        const float firstY = (static_cast<float>(winH) - totalH) * 0.5f;
        if (i < 0 || i >= 3)
            return {x, firstY, bw, bh, ""};
        return {x, firstY + static_cast<float>(i) * (bh + gap), bw, bh, labels[i]};
    }

    int GameScreen::pauseButtonAt(float mx, float my) const
    {
        for (int i = 0; i < 3; ++i)
        {
            if (i == 1 && online() && (!isHost_ || !gameStarted_))
                continue; // en reseau, seule l'hote demande la sauvegarde autoritaire
            const PauseButton b = pauseButton(i);
            if (mx >= b.x && mx <= b.x + b.w && my >= b.y && my <= b.y + b.h)
                return i;
        }
        return -1;
    }

    void GameScreen::drawPauseMenu()
    {
        int winW = 0;
        int winH = 0;
        SDL_GetWindowSize(window_, &winW, &winH);
        const float w = static_cast<float>(winW), h = static_cast<float>(winH);

        setColor(renderer_, Rgba{8, 9, 14, 200});
        SDL_FRect veil{0, 0, w, h};
        SDL_RenderFillRect(renderer_, &veil);

        auto centered = [&](const std::string &s, float scale, float y, Rgba c)
        {
            const float tw = static_cast<float>(s.size()) * 8.f * scale;
            setColor(renderer_, c);
            drawText((w - tw) * 0.5f, y, s, scale);
        };
        centered("PAUSE", 3.0f, h / 2.f - 190.f, kText);

        for (int i = 0; i < 3; ++i)
        {
            const PauseButton b = pauseButton(i);
            const bool disabled = (i == 1 && online() && (!isHost_ || !gameStarted_));
            const bool hot = (i == pauseHover_) && !disabled;

            setColor(renderer_, hot ? Rgba{40, 45, 66, 255} : kPanel);
            drawRoundedRect(b.x, b.y, b.w, b.h, 14.f);

            const Rgba accent = (i == 1) ? kGood : (i == 0 ? kP1 : kP2);
            setColor(renderer_, disabled ? kTextDim
                                         : withAlpha(accent, hot ? 255 : 130));
            drawRoundedRect(b.x, b.y, 7.f, b.h, 3.f);

            const float scale = 2.0f;
            const float tw = std::strlen(b.label) * 8.f * scale;
            setColor(renderer_, disabled ? kTextDim : kText);
            drawText(b.x + (b.w - tw) * 0.5f + 3.f, b.y + (b.h - 8.f * scale) * 0.5f, b.label, scale);
        }

        if (SDL_GetTicks() < savedMsgUntil_ && !saveStatus_.empty())
            centered(saveStatus_, 1.15f, pauseButton(2).y + pauseButton(2).h + 14.f, saveStatus_.find("Echec") != std::string::npos || saveStatus_.find("Refus") != std::string::npos ? kP2 : kGood);

        centered("Echap : reprendre", 1.0f, h - 28.f, kTextDim);
    }

    void GameScreen::handlePauseClick(float mx, float my)
    {
        const int i = pauseButtonAt(mx, my);
        if (i == 0)
        {
            paused_ = false;
            pauseHover_ = -1;
        }
        else if (i == 1)
        {
            if (online())
            {
                if (!isHost_ || !gameStarted_)
                    return;
                if (!net_ || !net_->sendSave())
                {
                    savePending_ = false;
                    saveStatus_ = "Echec de l'envoi de la sauvegarde";
                    savedMsgUntil_ = SDL_GetTicks() + 5000;
                    setMessage(saveStatus_);
                }
                else
                {
                    savePending_ = true;
                    saveStatus_ = "Sauvegarde en cours...";
                    savedMsgUntil_ = SDL_GetTicks() + 30000;
                }
            }
            else if (game_.saveToFile("save.txt", static_cast<int>(mode_), std::vector<std::string>(playerNames_, playerNames_ + 4)))
            {
                saveStatus_ = "Partie sauvegardee.";
                savedMsgUntil_ = SDL_GetTicks() + 4000;
            }
            else
            {
                saveStatus_ = "Echec de l'ecriture de save.txt";
                savedMsgUntil_ = SDL_GetTicks() + 5000;
                setMessage(saveStatus_);
            }
        }
        else if (i == 2)
        {
            wantsMenu_ = true;
            paused_ = false;
        }
    }

    void GameScreen::drawEliminationBanner()
    {
        if (SDL_GetTicks() >= eliminationUntil_)
            return;
        int winW = 0;
        int winH = 0;
        SDL_GetWindowSize(window_, &winW, &winH);
        const float w = static_cast<float>(winW);
        const bool isMe = online() && eliminatedPlayer_ == myPlayer_;
        const std::string who = playerName(eliminatedPlayer_);

        if (isMe)
        {
            const std::string big = "Vous avez ete elimine";
            const float scale = 3.0f;
            const float tw = static_cast<float>(big.size()) * 8.f * scale;
            setColor(renderer_, Rgba{10, 12, 18, 220});
            drawRoundedRect((w - tw) * 0.5f - 20.f, 200.f, tw + 40.f, 70.f, 14.f);
            setColor(renderer_, kP2);
            drawText((w - tw) * 0.5f, 218.f, big, scale);
        }
        else
        {
            const std::string small = who + " a ete elimine";
            const float scale = 1.6f;
            const float tw = static_cast<float>(small.size()) * 8.f * scale;
            setColor(renderer_, Rgba{10, 12, 18, 220});
            drawRoundedRect((w - tw) * 0.5f - 14.f, 200.f, tw + 28.f, 36.f, 10.f);
            setColor(renderer_, kText);
            drawText((w - tw) * 0.5f, 208.f, small, scale);
        }
    }

} // namespace ng