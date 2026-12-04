#include "GameScreen_Internal.h"
#include <exception>

namespace ng
{
    namespace
    {
        std::string lobbyRejectText(const std::string &code)
        {
            if (code == "NAME_TAKEN")
                return "Ce nom est deja utilise.";
            if (code == "LOBBY_FULL")
                return "Le lobby est complet (4 joueurs max).";
            if (code == "INVALID_NAME" || code == "NAME_REQUIRED")
                return "Nom invalide.";
            if (code == "NEED_TWO_PLAYERS")
                return "Il faut au moins 2 joueurs pour lancer.";
            if (code == "NOT_HOST")
                return "Seul l'hote peut lancer la partie.";
            return "Connexion refusee : " + code;
        }
    }

    GameScreen::GameScreen(int width, int height) : game_(width, height) {}

    GameScreen::GameScreen(Game loaded, GameMode mode) : game_(std::move(loaded)), resumed_(true)
    {
        setMode(mode);
    }

    GameScreen::~GameScreen()
    {
        if (aiThread_.joinable())
            aiThread_.join();
        if (renderer_)
            SDL_DestroyRenderer(renderer_);
        if (window_)
            SDL_DestroyWindow(window_);
    }

    void GameScreen::tryReconnect()
    {
        const Uint64 now = SDL_GetTicks();
        if (now < nextRetryTicks_)
            return;
        nextRetryTicks_ = now + std::min<Uint64>(5000, 1000 * (retryCount_ + 1));
        ++retryCount_;
        auto fresh = std::make_unique<net::NetClient>();
        if (!fresh->connectTo(host_, port_) || !fresh->sendCommand("NAME " + playerName_))
        {
            setMessage("Reconnexion... (essai " + std::to_string(retryCount_) + ")");
            return;
        }
        net_ = std::move(fresh);
        connectionLost_ = false;
        gameStarted_ = false;
        opponentLeft_ = false;
        lobbyMode_ = false;
        lobbyRejected_ = false;
        lobbyEntries_.clear();
        replaying_ = true;
        retryCount_ = 0;
        setMessage("Reconnecte, synchronisation...");
    }

    bool GameScreen::connectOnline(const std::string &host, int port, const std::string &name)
    {
        host_ = host;
        port_ = port;
        playerName_ = name;
        net_ = std::make_unique<net::NetClient>();
        if (!net_->connectTo(host, port))
        {
            net_.reset();
            return false;
        }

        if (!net_->sendCommand("NAME " + name))
        {
            net_.reset();
            return false;
        }

        // Attend le WELCOME (max 5 s) ou REJECT avant d'afficher le lobby
        const Uint64 t0 = SDL_GetTicks();
        while (SDL_GetTicks() - t0 < 5000)
        {
            if (auto m = net_->poll())
            {
                if (m->type == net::MsgType::Welcome)
                {
                    myPlayer_ = m->you;
                    isHost_ = m->host;
                    game_ = Game(m->width, m->height);
                    invalidateHighlightCache();
                    resumed_ = m->resumed;
                    lobbyMode_ = true;
                    return true;
                }
                if (m->type == net::MsgType::Reject)
                {
                    lobbyRejected_ = true;
                    lobbyMode_ = true;
                    lobbyError_ = lobbyRejectText(m->code);
                    return true;
                }
                if (m->type == net::MsgType::Disconnected)
                    break;
            }
            SDL_Delay(10);
        }
        net_.reset();
        return false;
    }

    bool GameScreen::startOnlineGame()
    {
        return online() && isHost_ && lobbyEntries_.size() >= 2 && net_->sendCommand("START_GAME");
    }

    bool GameScreen::canAct() const
    {
        if (lobbyMode_ || paused_ || game_.isOver() || isComputerTurn())
            return false;
        if (online())
            return gameStarted_ && !opponentLeft_ && !connectionLost_ && !replaying_ && currentActor() == myPlayer_;
        return true;
    }

    void GameScreen::pollNetwork()
    {
        if (!net_)
            return;
        while (auto m = net_->poll())
        {
            switch (m->type)
            {
            case net::MsgType::Welcome:
                // Le serveur renvoie WELCOME
                myPlayer_ = m->you;
                isHost_ = m->host;
                resumed_ = m->resumed;
                if (myPlayer_ == Player::One || myPlayer_ == Player::Two || myPlayer_ == Player::Three || myPlayer_ == Player::Four)
                {
                    const int seat = static_cast<int>(myPlayer_);
                    if (playerNames_[seat].empty())
                        playerNames_[seat] = playerName_;
                }
                if (replaying_)
                {
                    game_ = Game(m->width, m->height);
                    invalidateHighlightCache();
                    syncHp();
                }
                break;
            case net::MsgType::Snapshot:
                try
                {
                    game_.restoreNetworkState(m->players, m->phase, m->current, m->relocating, m->placed, m->hp, m->cells, m->winner);
                    onlinePlayers_ = m->players;
                    gameStarted_ = true;
                    lobbyMode_ = false;
                    replaying_ = false;
                    connectionLost_ = false;
                    opponentLeft_ = false;
                    syncHp();
                    setMessage("Partie resynchronisee.");
                }
                catch (const std::exception &)
                {
                    connectionLost_ = true;
                    setMessage("Etat de reprise invalide.");
                }
                break;
            case net::MsgType::Lobby:
                lobbyMode_ = true;
                lobbyEntries_ = m->lobby;
                for (const auto &entry : lobbyEntries_)
                    if (entry.seat >= 1 && entry.seat <= kMaxPlayers)
                        playerNames_[entry.seat - 1] = entry.name;
                isHost_ = false;
                for (const auto &entry : lobbyEntries_)
                    if (entry.seat == static_cast<int>(myPlayer_) + 1)
                        isHost_ = entry.host;
                lobbyError_.clear();
                break;
            case net::MsgType::HostLeft:
                // L'hote a quitte : on coupe la connexion et on revient au menu
                savePending_ = false;
                connectionLost_ = false;
                gameStarted_ = false;
                lobbyMode_ = false;
                paused_ = false;
                wantsMenu_ = true;
                menuNotice_ = "L'hote a quitte la partie. Vous etes de retour au menu.";
                setMessage(menuNotice_);
                if (net_)
                    net_->disconnect();
                net_.reset();
                return;
            case net::MsgType::PlayerReturned:
                opponentLeft_ = false;
                setMessage("Joueur " + std::to_string(m->leftSeat) + " reconnecte.");
                break;
            case net::MsgType::PlayerLeft:
                opponentLeft_ = true;
                setMessage("Joueur " + std::to_string(m->leftSeat) + " deconnecte.");
                break;
            case net::MsgType::Start:
            {
                // Le serveur compacte les connexions
                for (int i = 0; i < kMaxPlayers; ++i)
                    playerNames_[i].clear();
                for (size_t i = 0; i < lobbyEntries_.size() && i < static_cast<size_t>(kMaxPlayers); ++i)
                    playerNames_[i] = lobbyEntries_[i].name;
                onlinePlayers_ = m->players;
                game_.setPlayerCount(m->players);
                lobbyMode_ = false;
                const bool wasReplay = replaying_;
                gameStarted_ = true;
                lobbyMode_ = false;
                lobbyRejected_ = false;
                lobbyError_.clear();
                replaying_ = false;
                syncHp();
                if (wasReplay)
                    setMessage("Partie reprise.");
                else
                    setMessage(myPlayer_ == Player::One ? "A vous : placez votre base." : "L'adversaire place sa base.");
                break;
            }
            case net::MsgType::ActionMsg:
                afterStateChange(net::apply(game_, m->action));
                if (replaying_)
                    syncHp(); // evite un faux flash de PV perdu
                break;
            case net::MsgType::Saved:
                savePending_ = false;
                saveStatus_ = "Partie sauvegardee par le serveur.";
                savedMsgUntil_ = SDL_GetTicks() + 4000;
                setMessage(saveStatus_);
                break;
            case net::MsgType::Reject:
                if (!gameStarted_)
                {
                    lobbyRejected_ = true;
                    lobbyMode_ = true;
                    lobbyError_ = lobbyRejectText(m->code);
                }
                else if (m->code == "SAVE_FAILED")
                {
                    savePending_ = false;
                    saveStatus_ = "Echec de l'ecriture de save.txt sur le serveur";
                    savedMsgUntil_ = SDL_GetTicks() + 5000;
                    setMessage(saveStatus_);
                }
                else if (m->code == "NOT_HOST")
                {
                    savePending_ = false;
                    saveStatus_ = "Seul l'hote peut sauvegarder la partie";
                    savedMsgUntil_ = SDL_GetTicks() + 5000;
                    setMessage(saveStatus_);
                }
                else if (m->code == "GAME_NOT_STARTED")
                    setMessage("La partie n'est pas encore lancee");
                else
                {
                    if (savePending_)
                    {
                        savePending_ = false;
                        saveStatus_ = m->code.empty() ? describe(m->reason) : "Refus : " + m->code;
                        savedMsgUntil_ = SDL_GetTicks() + 5000;
                        setMessage(saveStatus_);
                    }
                    else
                        setMessage(m->code.empty() ? describe(m->reason) : "Refus : " + m->code);
                }
                break;

            case net::MsgType::Disconnected:
                if (lobbyRejected_)
                    break;
                if (savePending_)
                {
                    savePending_ = false;
                    saveStatus_ = "Connexion perdue pendant la sauvegarde";
                    savedMsgUntil_ = SDL_GetTicks() + 5000;
                }
                connectionLost_ = true;
                gameStarted_ = false;
                replaying_ = false;
                nextRetryTicks_ = 0;
                retryCount_ = 0;
                setMessage("Connexion perdue. Reconnexion...");
                break;
            }
        }
    }

    void GameScreen::sendClick(Pos p)
    {
        if (!net_)
            return;
        net::Action a;
        a.pos = p;
        switch (game_.phase())
        {
        case Phase::PlaceBaseP1:
        case Phase::PlaceBaseP2:
        case Phase::PlaceBaseP3:
        case Phase::PlaceBaseP4:
            a.kind = net::ActionKind::Base;
            break;
        case Phase::PlaySquares:
            a.kind = net::ActionKind::Square;
            break;
        case Phase::RelocateBase:
            a.kind = net::ActionKind::Relocate;
            break;
        default:
            return;
        }
        net_->send(a);
    }

    void GameScreen::sendEndTurn()
    {
        if (!net_)
            return;
        net::Action a;
        a.kind = net::ActionKind::End;
        net_->send(a);
    }

    bool GameScreen::init()
    {
        const Board &b = game_.board();
        cellSize_ = std::max(6, std::min(28, 900 / std::max(b.width(), b.height())));

        const int w = std::max(b.width() * cellSize_, 560);
        const int h = b.height() * cellSize_ + static_cast<int>(kHudHeight);

        if (!SDL_CreateWindowAndRenderer("NervousGAME", w, h, SDL_WINDOW_RESIZABLE, &window_, &renderer_))
        {
            SDL_Log("CreateWindow: %s", SDL_GetError());
            return false;
        }
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        resetView();

        syncHp();
        lastTicks_ = SDL_GetTicks();

        // Purge les événements hérités du menu : évite un double clic fantôme.
        SDL_RaiseWindow(window_);
        SDL_PumpEvents();
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        startTicks_ = SDL_GetTicks();

        if (online())
            setMessage("Connecte. En attente d'un adversaire...");
        else if (resumed_)
            setMessage("Partie reprise.");
        else
            setMessage("J1 : placez votre base.");

        // Un START deja arrive pendant la creation de la fenetre est traite ici.
        if (online())
            pollNetwork();
        return true;
    }

    void GameScreen::clampView()
    {
        if (!window_)
            return;
        int winW = 0, winH = 0;
        SDL_GetWindowSize(window_, &winW, &winH);
        const float mapW = static_cast<float>(game_.board().width()) * static_cast<float>(cellSize_);
        const float mapH = static_cast<float>(game_.board().height()) * static_cast<float>(cellSize_);
        const float viewW = static_cast<float>(winW);
        const float viewH = std::max(0.f, static_cast<float>(winH) - kHudHeight);
        viewX_ = std::round(mapW <= viewW ? (viewW - mapW) * 0.5f : std::clamp(viewX_, viewW - mapW, 0.f));
        viewY_ = std::round(mapH <= viewH ? (viewH - mapH) * 0.5f : std::clamp(viewY_, viewH - mapH, 0.f));
    }

    void GameScreen::resetView()
    {
        const Board &b = game_.board();
        cellSize_ = std::max(6, std::min(28, 900 / std::max(b.width(), b.height())));
        viewX_ = viewY_ = 0.f;
        clampView();
    }

    void GameScreen::panView(float dx, float dy)
    {
        viewX_ += dx;
        viewY_ += dy;
        clampView();
        hasCachedHover_ = false;
    }

    float GameScreen::cellScreenX(int x) const
    {
        return std::round(viewX_) + static_cast<float>(x) * static_cast<float>(cellSize_);
    }

    float GameScreen::cellScreenY(int y) const
    {
        return kHudHeight + std::round(viewY_) + static_cast<float>(y) * static_cast<float>(cellSize_);
    }

    void GameScreen::visibleCellBounds(int *x0, int *y0, int *x1, int *y1) const
    {
        int winW = 0, winH = 0;
        SDL_GetWindowSize(window_, &winW, &winH);
        const int W = game_.board().width(), H = game_.board().height();
        *x0 = std::max(0, static_cast<int>(std::floor((0.f - viewX_) / static_cast<float>(cellSize_))) - 1);
        *y0 = std::max(0, static_cast<int>(std::floor((0.f - viewY_) / static_cast<float>(cellSize_))) - 1);
        *x1 = std::min(W, static_cast<int>(std::ceil((static_cast<float>(winW) - viewX_) / static_cast<float>(cellSize_))) + 1);
        *y1 = std::min(H, static_cast<int>(std::ceil((static_cast<float>(winH) - kHudHeight - viewY_) / static_cast<float>(cellSize_))) + 1);
    }

    void GameScreen::setMode(GameMode m)
    {
        mode_ = m;
        aiLevel_ = (m == GameMode::VsComputerHard) ? AiLevel::Hard : AiLevel::Easy;
    }

} // namespace ng