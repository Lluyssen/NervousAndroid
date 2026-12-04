#include "MenuScreen.h"
#include "Types.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <fstream>

namespace ng
{

    namespace
    {
        struct Color
        {
            Uint8 r, g, b, a;
        };
        constexpr Color kBg{16, 18, 26, 255};
        constexpr Color kPanel{26, 29, 42, 255};
        constexpr Color kPanelHi{40, 45, 66, 255};
        constexpr Color kText{236, 239, 248, 255};
        constexpr Color kTextDim{140, 148, 172, 255};
        constexpr Color kP1{64, 140, 255, 255};
        constexpr Color kP2{255, 92, 108, 255};

        void setColor(SDL_Renderer *r, Color c) { SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a); }
        Color withAlpha(Color c, Uint8 a) { return Color{c.r, c.g, c.b, a}; }

        constexpr int kWinW = 560, kWinH = 620;
    } // namespace

    MenuScreen::~MenuScreen()
    {
        if (renderer_)
            SDL_DestroyRenderer(renderer_);
        if (window_)
            SDL_DestroyWindow(window_);
    }

    bool MenuScreen::init()
    {
        if (!SDL_CreateWindowAndRenderer("Jeu de carres - Menu", kWinW, kWinH, 0,                                          &window_, &renderer_))
        {
            SDL_Log("CreateWindow: %s", SDL_GetError());
            return false;
        }
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_StartTextInput(window_);
        showPage(Page::Main);
        lastTicks_ = SDL_GetTicks();
        return true;
    }

    // Deux colonnes centrees : [ - ][ champ ][ + ] pour chacune.
    float MenuScreen::colX(Field f) const
    {
        const float colW = kStepW + kStepGap + kFieldW + kStepGap + kStepW;
        const float left = (kWinW - (2 * colW + kColGap)) / 2.f;
        return f == Field::Width ? left : left + colW + kColGap;
    }

    bool MenuScreen::hitField(Field f, float mx, float my) const
    {
        const float fx = colX(f) + kStepW + kStepGap;
        return mx >= fx && mx <= fx + kFieldW && my >= kFieldY && my <= kFieldY + kFieldH;
    }

    bool MenuScreen::hitStep(Field f, int delta, float mx, float my) const
    {
        const float x = delta < 0 ? colX(f) : colX(f) + kStepW + kStepGap + kFieldW + kStepGap;
        return mx >= x && mx <= x + kStepW && my >= kFieldY && my <= kFieldY + kStepH;
    }

    void MenuScreen::stepField(Field f, int delta)
    {
        std::string &d = (f == Field::Width) ? draftW_ : draftH_;
        int v = 0;
        if (!d.empty() && d.size() <= 3)
            v = std::stoi(d);
        else
            v = (f == Field::Width) ? gridW_ : gridH_; // repart de la taille actuelle
        v = std::clamp(v + delta, kMinGridDimension, kMaxGridDimension);
        d = std::to_string(v);
        focus_ = f;
        fresh_ = false;
        sizeError_ = false;
    }

    void MenuScreen::showPage(Page p)
    {
        if (p == Page::Size)
        {
            focus_ = Field::Width;
            draftW_ = std::to_string(gridW_);
            draftH_ = std::to_string(gridH_);
            sizeError_ = false;
            fresh_ = true;
        }
        page_ = p;
        selected_ = 0;
        hover_ = -1;
        buttonCount_ = 0;

        const float bw = 400.f, bh = 78.f, gap = 22.f;
        const float x = (kWinW - bw) / 2.f;
        float y = 190.f;

        auto add = [&](const char *label, const char *sub, GameMode m, int go,                        bool back = false, bool load = false)
        {
            Button b;
            b.label = label;
            b.sub = sub;
            b.mode = m;
            b.goPage = go;
            b.isBack = back;
            b.isLoad = load;
            if (back)
            {
                const float rw = 200.f, rh = 50.f;
                y += 8.f;
                b.x = (kWinW - rw) / 2.f;
                b.y = y;
                b.w = rw;
                b.h = rh;
                y += rh + gap;
            }
            else
            {
                b.x = x;
                b.y = y;
                b.w = bw;
                b.h = bh;
                y += bh + gap;
            }
            buttons_[buttonCount_++] = b;
        };
        auto P = [](Page q)
        { return static_cast<int>(q); };

        switch (p)
        {
        case Page::Main:
            add("Offline", "Jouer sur cet ordinateur", GameMode::None, P(Page::Offline));
            add("Online", "Jouer en reseau", GameMode::None, P(Page::Online));
            break;

        case Page::Offline:
            add("1 contre 1", "Deux joueurs, meme ecran", GameMode::None, P(Page::NewOrLoad));
            add("Ordinateur", "Jouer contre l'IA", GameMode::None, P(Page::Computer));
            add("< Retour", "", GameMode::None, P(Page::Main), true);
            break;

        case Page::Computer:
            add("Simple", "IA facile", GameMode::VsComputerEasy, -1);
            add("Expert", "IA qui anticipe", GameMode::VsComputerHard, -1);
            add("< Retour", "", GameMode::None, P(Page::Offline), true);
            break;

        case Page::Online:
            add("Heberger", "Lancer un serveur", GameMode::None, P(Page::Name));
            add("Rejoindre", "Se connecter a un hote", GameMode::None, P(Page::Name));
            add("< Retour", "", GameMode::None, P(Page::Main), true);
            break;

        case Page::Name:
        {
            Button connect;
            connect.label = "Continuer";
            connect.sub = "Utiliser ce nom dans le lobby";
            connect.mode = pendingMode_;
            connect.x = x;
            connect.y = 340.f;
            connect.w = bw;
            connect.h = bh;
            buttons_[buttonCount_++] = connect;
            Button back;
            back.label = "< Retour";
            back.mode = GameMode::None;
            back.goPage = P(Page::Online);
            back.isBack = true;
            back.x = (kWinW - 200.f) / 2.f;
            back.y = 440.f;
            back.w = 200.f;
            back.h = 50.f;
            buttons_[buttonCount_++] = back;
            break;
        }

        case Page::NewOrLoad:
            add("Nouvelle partie", "Choisir la taille de la grille", GameMode::None, P(Page::Size));
            if (std::ifstream("save.txt").good())
                add("Charger", "Reprendre la partie", pendingMode_, -1, false, true);
            add("< Retour", "", GameMode::None,                 P(pendingMode_ == GameMode::Host ? Page::Online : Page::Offline), true);
            break;

        case Page::Size:
        {
            // Boutons placés sous les champs (y = 330 et suivants).
            float by = 340.f;
            Button lancer;
            lancer.label = "Lancer la partie";
            lancer.sub = "Valider la taille";
            lancer.mode = pendingMode_;
            lancer.goPage = -1;
            lancer.x = x;
            lancer.y = by;
            lancer.w = bw;
            lancer.h = bh;
            buttons_[buttonCount_++] = lancer;

            by += bh + gap;
            Button retour;
            retour.label = "< Retour";
            retour.mode = GameMode::None;
            retour.goPage = P(Page::NewOrLoad);
            retour.isBack = true;
            retour.x = (kWinW - 200.f) / 2.f;
            retour.y = by;
            retour.w = 200.f;
            retour.h = 50.f;
            buttons_[buttonCount_++] = retour;
            break;
        }
        }
    }

    int MenuScreen::buttonAt(float mx, float my) const
    {
        for (int i = 0; i < buttonCount_; ++i)
        {
            const Button &b = buttons_[i];
            if (mx >= b.x && mx <= b.x + b.w && my >= b.y && my <= b.y + b.h)
                return i;
        }
        return -1;
    }

    bool MenuScreen::commitSize()
    {
        auto parse = [](const std::string &s, int &out)
        {
            if (s.empty() || s.size() > 3)
                return false;
            for (char c : s)
                if (c < '0' || c > '9')
                    return false;
            int v = std::stoi(s);
            if (v < kMinGridDimension || v > kMaxGridDimension)
                return false;
            out = v;
            return true;
        };
        int w = 0, h = 0;
        if (!parse(draftW_, w) || !parse(draftH_, h))
            return false;
        gridW_ = w;
        gridH_ = h;
        return true;
    }

    void MenuScreen::activate(int i)
    {
        if (i < 0 || i >= buttonCount_)
            return;
        const Button b = buttons_[i]; // copie : showPage() reecrit le tableau

        if (b.goPage >= 0)
        {
            // Entree dans NewOrLoad : on retient le mode selon la page d'origine.
            if (page_ == Page::Online)
                pendingMode_ = (i == 0) ? GameMode::Host : GameMode::Join;
            else if (static_cast<Page>(b.goPage) == Page::NewOrLoad && page_ == Page::Offline)
                pendingMode_ = GameMode::LocalOneVsOne;
            if (static_cast<Page>(b.goPage) == Page::Name)
            {
                nameError_ = false;
                playerName_ = "";
            }
            if (static_cast<Page>(b.goPage) == Page::NewOrLoad && page_ == Page::Name)
                pendingMode_ = GameMode::Host;
            showPage(static_cast<Page>(b.goPage));
            return;
        }

        if (page_ == Page::Name && !b.isBack)
        {
            if (playerName_.empty() || playerName_.size() > 16)
            {
                nameError_ = true;
                return;
            }
            for (unsigned char c : playerName_)
                if (!(std::isalnum(c) || c == '_' || c == '-'))
                {
                    nameError_ = true;
                    return;
                }
            if (pendingMode_ == GameMode::Host)
            {
                showPage(Page::NewOrLoad);
                return;
            }
        }

        // Bouton final : sur la page Size, on valide la taille avant de lancer.
        if (page_ == Page::Size && !b.isBack)
        {
            if (!commitSize())
            {
                sizeError_ = true;
                return;
            }
        }

        choice_ = b.mode;
        loadRequested_ = b.isLoad;
        running_ = false;
    }

    void MenuScreen::handleEvent(const SDL_Event &e)
    {
        switch (e.type)
        {
        case SDL_EVENT_QUIT:
            choice_ = GameMode::None;
            running_ = false;
            break;

        case SDL_EVENT_MOUSE_MOTION:
        {
            int h = buttonAt(e.motion.x, e.motion.y);
            hover_ = h;
            if (h >= 0)
                selected_ = h;
            break;
        }

        case SDL_EVENT_MOUSE_BUTTON_UP:
        {
            if (e.button.button != SDL_BUTTON_LEFT)
                break;
            const float mx = e.button.x, my = e.button.y;

            if (page_ == Page::Size)
            {
                for (Field f : {Field::Width, Field::Height})
                {
                    if (hitStep(f, -1, mx, my))
                    {
                        stepField(f, -1);
                        return;
                    }
                    if (hitStep(f, +1, mx, my))
                    {
                        stepField(f, +1);
                        return;
                    }
                    if (hitField(f, mx, my))
                    {
                        focus_ = f;
                        (f == Field::Width ? draftW_ : draftH_).clear();
                        fresh_ = false;
                        sizeError_ = false;
                        return;
                    }
                }
            }
            activate(buttonAt(mx, my));
            break;
        }

        case SDL_EVENT_TEXT_INPUT:
            if (page_ == Page::Name)
            {
                for (unsigned char c : std::string(e.text.text))
                {
                    if (playerName_.size() >= 16)
                        break;
                    if (std::isalnum(c) || c == '_' || c == '-')
                        playerName_ += static_cast<char>(c);
                }
                nameError_ = false;
            }
            else if (page_ == Page::Size)
            {
                std::string &d = (focus_ == Field::Width) ? draftW_ : draftH_;
                for (char c : std::string(e.text.text))
                {
                    if (c < '0' || c > '9')
                        continue;
                    if (d.size() >= 3)
                        break;
                    d += c;
                }
                sizeError_ = false;
            }
            break;

        case SDL_EVENT_KEY_DOWN:
        {
            const SDL_Keycode k = e.key.key;

            if (page_ == Page::Name && k == SDLK_BACKSPACE)
            {
                if (!playerName_.empty())
                    playerName_.pop_back();
                nameError_ = false;
                return;
            }
            if (page_ == Page::Size)
            {
                if (k == SDLK_TAB)
                {
                    focus_ = (focus_ == Field::Width) ? Field::Height : Field::Width;
                    fresh_ = true;
                    return;
                }
                if (k == SDLK_UP)
                {
                    stepField(focus_, +1);
                    return;
                }
                if (k == SDLK_DOWN)
                {
                    stepField(focus_, -1);
                    return;
                }
                if (k == SDLK_BACKSPACE)
                {
                    std::string &d = (focus_ == Field::Width) ? draftW_ : draftH_;
                    if (!d.empty())
                        d.pop_back();
                    sizeError_ = false;
                    return;
                }
            }

            if (k == SDLK_ESCAPE)
            {
                switch (page_)
                {
                case Page::Main:
                    choice_ = GameMode::None;
                    running_ = false;
                    break;
                case Page::Offline:
                case Page::Online:
                    showPage(Page::Main);
                    break;
                case Page::Computer:
                    showPage(Page::Offline);
                    break;
                case Page::NewOrLoad:
                    showPage(pendingMode_ == GameMode::Host ? Page::Online
                                                            : Page::Offline);
                    break;
                case Page::Size:
                    showPage(Page::NewOrLoad);
                    break;
                case Page::Name:
                    showPage(Page::Online);
                    break;
                }
            }
            else if (k == SDLK_UP)
                selected_ = (selected_ + buttonCount_ - 1) % buttonCount_;
            else if (k == SDLK_DOWN)
                selected_ = (selected_ + 1) % buttonCount_;
            else if (k == SDLK_RETURN || k == SDLK_SPACE)
                activate(selected_);
            break;
        }

        default:
            break;
        }
    }

    void MenuScreen::drawRoundedRect(float x, float y, float w, float h, float radius)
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
        int rr = static_cast<int>(radius);
        for (int i = 0; i < rr; ++i)
        {
            float dy = radius - static_cast<float>(i) - 0.5f;
            float dx = radius - std::sqrt(std::max(0.f, radius * radius - dy * dy));
            SDL_FRect top{x + dx, y + static_cast<float>(i), w - 2 * dx, 1.f};
            SDL_FRect bot{x + dx, y + h - 1 - static_cast<float>(i), w - 2 * dx, 1.f};
            SDL_RenderFillRect(renderer_, &top);
            SDL_RenderFillRect(renderer_, &bot);
        }
    }

    void MenuScreen::drawText(float x, float y, const std::string &s, float scale)
    {
        SDL_SetRenderScale(renderer_, scale, scale);
        SDL_RenderDebugText(renderer_, x / scale, y / scale, s.c_str());
        SDL_SetRenderScale(renderer_, 1.f, 1.f);
    }

    void MenuScreen::drawField(float x, float y, float w, const char *label, const std::string &value, bool focused)
    {
        // Libelle au-dessus, bien detache du champ.
        setColor(renderer_, kTextDim);
        drawText(x, kLabelY, label, 1.5f);

        setColor(renderer_, focused ? kPanelHi : kPanel);
        drawRoundedRect(x, y, w, kFieldH, 10.f);
        setColor(renderer_, focused ? kP1 : withAlpha(kP1, 110));
        SDL_FRect border{x, y, w, kFieldH};
        SDL_RenderRect(renderer_, &border);

        setColor(renderer_, kText);
        const float tw = static_cast<float>(value.size()) * 16.f;
        drawText(x + (w - tw) * 0.5f, y + 16.f, value.empty() ? "_" : value, 2.0f);
    }

    void MenuScreen::drawStep(float x, float y, const char *symbol)
    {
        setColor(renderer_, kPanel);
        drawRoundedRect(x, y, kStepW, kStepH, 10.f);
        setColor(renderer_, withAlpha(kP1, 150));
        SDL_FRect b{x, y, kStepW, kStepH};
        SDL_RenderRect(renderer_, &b);
        setColor(renderer_, kText);
        drawText(x + 14.f, y + 14.f, symbol, 2.5f);
    }

    void MenuScreen::render()
    {
        setColor(renderer_, kBg);
        SDL_RenderClear(renderer_);

        auto centered = [&](const std::string &s, float scale, float y, Color c)
        {
            float tw = static_cast<float>(s.size()) * 8.f * scale;
            setColor(renderer_, c);
            drawText((kWinW - tw) * 0.5f, y, s, scale);
        };

        // Titre : deux pastilles aux couleurs des joueurs + nom du jeu.
        float pulse = 0.7f + 0.3f * std::sin(time_ * 3.f);
        setColor(renderer_, withAlpha(kP1, static_cast<Uint8>(255 * pulse)));
        drawRoundedRect(kWinW / 2.f - 34, 52, 28, 28, 7.f);
        setColor(renderer_, withAlpha(kP2, static_cast<Uint8>(255 * pulse)));
        drawRoundedRect(kWinW / 2.f + 6, 52, 28, 28, 7.f);

        centered("NervousGAME", 3.0f, 100, kText);

        const char *subtitle =
            page_ == Page::Main ? "Choisissez un mode de jeu" : page_ == Page::Offline ? "Jouer hors ligne"
                                                            : page_ == Page::Computer  ? "Choisissez la difficulte"
                                                            : page_ == Page::Online    ? "Heberger ou rejoindre"
                                                            : page_ == Page::Name      ? "Saisissez votre nom (16 caracteres max)"
                                                            : page_ == Page::Size      ? "Taille de la grille"
                                                                                       : "Nouvelle partie ou reprise ?";
        centered(subtitle, 1.5f, 148, kTextDim);
        if (!notice_.empty())
            centered(notice_, 1.2f, 176.f, kP2);

        if (page_ == Page::Name)
        {
            const float fx = 90.f, fy = 220.f, fw = 380.f, fh = 58.f;
            setColor(renderer_, kPanelHi);
            drawRoundedRect(fx, fy, fw, fh, 10.f);
            setColor(renderer_, withAlpha(kP1, 180));
            SDL_FRect border{fx, fy, fw, fh};
            SDL_RenderRect(renderer_, &border);
            setColor(renderer_, kText);
            drawText(fx + 18.f, fy + 20.f, playerName_.empty() ? "_" : playerName_, 2.0f);
            centered("Lettres, chiffres, _ et -", 1.1f, 292.f, kTextDim);
            if (nameError_)
                centered("Nom invalide (1 a 16 caracteres)", 1.3f, 314.f, kP2);
        }

        // Page Size : champs, boutons - / + et message d'erreur.
        if (page_ == Page::Size)
        {
            for (Field f : {Field::Width, Field::Height})
            {
                const float cx = colX(f);
                const char *label = (f == Field::Width) ? "Largeur" : "Hauteur";
                const std::string &val = (f == Field::Width) ? draftW_ : draftH_;

                drawStep(cx, kFieldY, "-");
                drawField(cx + kStepW + kStepGap, kFieldY, kFieldW, label,                           val, focus_ == f);
                drawStep(cx + kStepW + kStepGap + kFieldW + kStepGap, kFieldY, "+");
            }
            if (sizeError_)
                centered("Valeurs entre 15 et 100", 1.4f, kErrorY, kP2);
            else
                centered("Saisir au clavier ou utiliser - / +", 1.2f, kErrorY, kTextDim);
        }

        for (int i = 0; i < buttonCount_; ++i)
        {
            const Button &b = buttons_[i];
            const bool sel = (i == selected_);
            const bool isBack = b.isBack;
            const bool opensSubmenu = (b.goPage >= 0) && !isBack;

            // Bleu : modes contre l'IA / hors ligne, rouge : modes a deux / reseau, gris : retour.
            const bool blue = b.mode == GameMode::VsComputerEasy ||
                              b.mode == GameMode::VsComputerHard ||
                              b.goPage == static_cast<int>(Page::Computer) ||
                              b.goPage == static_cast<int>(Page::Offline);
            const Color accent = isBack ? kTextDim : (blue ? kP1 : kP2);

            setColor(renderer_, sel ? kPanelHi : kPanel);
            drawRoundedRect(b.x, b.y, b.w, b.h, isBack ? 12.f : 14.f);

            setColor(renderer_, sel ? accent : withAlpha(accent, 110));
            drawRoundedRect(b.x, b.y, 7.f, b.h, 3.f);
            if (sel)
            {
                setColor(renderer_, withAlpha(accent, 200));
                SDL_FRect o{b.x, b.y, b.w, b.h};
                SDL_RenderRect(renderer_, &o);
            }

            if (isBack)
            {
                const float scale = 2.0f;
                const float tw = static_cast<float>(b.label.size()) * 8.f * scale;
                setColor(renderer_, sel ? kText : kTextDim);
                drawText(b.x + (b.w - tw) * 0.5f + 3.f, b.y + (b.h - 8.f * scale) * 0.5f, b.label, scale);
            }
            else
            {
                setColor(renderer_, kText);
                drawText(b.x + 28, b.y + 18, b.label, 2.0f);
                setColor(renderer_, kTextDim);
                drawText(b.x + 28, b.y + 48, b.sub, 1.5f);
            }

            // Fleche sur les boutons qui ouvrent un sous-menu.
            if (opensSubmenu)
            {
                setColor(renderer_, sel ? kText : kTextDim);
                drawText(b.x + b.w - 40, b.y + 26, ">", 3.0f);
            }
        }

        centered(page_ == Page::Name ? "Texte : saisir   Retour arriere : effacer   Entree : valider" : page_ == Page::Main ? "Haut/Bas : choisir   Entree : valider   Echap : quitter"
                                                                                                                            : "Haut/Bas : choisir   Entree : valider   Echap : retour",                  1.0f, kWinH - 28, kTextDim);

        SDL_RenderPresent(renderer_);
    }

    GameMode MenuScreen::run()
    {
        while (running_)
        {
            SDL_Event e;
            while (SDL_PollEvent(&e))
                handleEvent(e);
            Uint64 now = SDL_GetTicks();
            time_ += static_cast<float>(now - lastTicks_) / 1000.f;
            lastTicks_ = now;
            render();
            SDL_Delay(16);
        }
        SDL_StopTextInput(window_);
        return choice_;
    }

} // namespace ng