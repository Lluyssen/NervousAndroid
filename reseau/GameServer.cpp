#include "GameServer.h"
#include "Socket.h"

#include "NetCompat.h"
#include "SavePath.h"

#include <iostream>
#include <utility>
#include <vector>

using namespace ng;
using namespace ng::net;

namespace ng::server
{

    GameServer::GameServer(int port, int width, int height, bool loadSave)
        : port_(port), width_(width), height_(height), loadSave_(loadSave)
    {
    }

    GameServer::~GameServer()
    {
        for (auto &c : clients_)
            c.close();
        if (listenFd_ >= 0)
            net::sockClose(listenFd_);
    }

    bool GameServer::init()
    {
        if (loadSave_)
        {
            const std::string saveFile = savePath();
            auto loaded = Game::loadFromFile(saveFile);
            if (!loaded)
            {
                std::cerr << "Unable to load " << saveFile << "\n";
                return false;
            }
            game_ = std::make_unique<Game>(std::move(*loaded));
            width_ = game_->board().width();
            height_ = game_->board().height();
        }
        else
            game_ = std::make_unique<Game>(width_, height_);

        listenFd_ = createListener(port_, cfg::ListenBacklog);
        if (listenFd_ < 0)
        {
            perror("listen");
            return false;
        }
        return true;
    }

    void GameServer::run()
    {
        while (!shuttingDown_)
        {
            net::PollFd fds[cfg::MaxSlots + 1]{};
            fds[0] = net::makePollFd(listenFd_, POLLIN);
            for (int i = 0; i < cfg::MaxSlots; ++i)
                fds[i + 1] = net::makePollFd(clients_[i].fd, POLLIN);

            if (net::sockPoll(fds, cfg::MaxSlots + 1, cfg::PollTimeoutMs) < 0)
                continue;

            const bool startedAtPoll = started_;

            if (started_)
                checkReconnectTimeouts();

            if (fds[0].revents & POLLIN)
                acceptNewClient();

            for (int i = 0; i < cfg::MaxSlots && !shuttingDown_; ++i)
            {
                if (started_ && !startedAtPoll)
                    break; // la partie vient de démarrer : les sièges ont été réordonnés

                const short ev = fds[i + 1].revents;
                if (clients_[i].connected() && (ev & (POLLIN | POLLHUP | POLLERR)))
                    readFromClient(i);
            }
        }
    }

    void GameServer::acceptNewClient()
    {
        const int fd = net::sockAccept(listenFd_);
        if (fd < 0)
            return;

        const int maxSlot = started_ ? cfg::MaxSlots : cfg::MaxPlayers;
        int slot = -1;
        for (int i = 0; i < maxSlot; ++i)
        {
            if (!clients_[i].connected())
            {
                slot = i;
                break;
            }
        }

        if (slot < 0)
        {
            Client tmp;
            tmp.fd = fd;
            tmp.send("REJECT LOBBY_FULL");
            tmp.close();
            return;
        }

        Client &c = clients_[slot];
        c.fd = fd;
        c.buf.clear();
        c.awaitingName = true;
        if (!started_)
        {
            c.name.clear();
            c.named = false;
        }
    }

    void GameServer::readFromClient(int i)
    {
        Client &c = clients_[i];

        char buffer[1024];
        const auto n = net::sockRecv(c.fd, buffer, sizeof buffer);
        if (n <= 0)
        {
            onDisconnect(i);
            return;
        }

        c.buf.append(buffer, static_cast<std::size_t>(n));

        if (c.buf.size() > cfg::MaxBufferSize)
        {
            onDisconnect(i);
            return;
        }

        std::size_t pos;
        while (clients_[i].connected() && (pos = clients_[i].buf.find('\n')) != std::string::npos)
        {
            std::string line = clients_[i].buf.substr(0, pos);
            clients_[i].buf.erase(0, pos + 1);
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            processLine(i, line);
        }
    }

    void GameServer::onDisconnect(int i)
    {
        Client &c = clients_[i];
        const bool wasNamed = c.named;
        c.close();

        if (started_)
        {
            if (i == hostSeat_)
            {
                onHostLeft();
                return;
            }
            if (wasNamed)
            {
                c.disconnectedAt = std::chrono::steady_clock::now();
                ServerMsg m;
                m.type = MsgType::PlayerLeft;
                m.leftSeat = i + 1;
                broadcast(encode(m));
            }
            return;
        }

        if (wasNamed)
        {
            c.resetIdentity();
            broadcastLobby();
        }
    }

    void GameServer::onHostLeft()
    {
        ServerMsg left;
        left.type = MsgType::HostLeft;
        broadcast(encode(left));
        shutdown();
    }

    void GameServer::shutdown()
    {
        for (auto &c : clients_)
            c.close();
        shuttingDown_ = true;
    }

    void GameServer::reject(int i, const std::string &reason)
    {
        Client &c = clients_[i];
        if (!c.connected())
            return;

        ServerMsg m;
        m.type = MsgType::Reject;
        m.code = reason;
        c.send(encode(m));
        c.close();
    }

    void GameServer::checkReconnectTimeouts()
    {
        const auto now = std::chrono::steady_clock::now();

        for (int i = 0; i < game_->playerCount(); ++i)
        {
            Client &c = clients_[i];
            if (!c.named || c.connected() || !c.hasDisconnectTime())
                continue;
            if (now - c.disconnectedAt <= cfg::ReconnectDelay)
                continue;

            game_->eliminatePlayer(static_cast<Player>(i));
            c.resetIdentity();
            broadcast(encode(buildSnapshot()));
        }
    }

    void GameServer::processLine(int i, const std::string &line)
    {
        Client &c = clients_[i];

        if (!c.named || c.awaitingName)
        {
            handleName(i, line);
            return;
        }

        if (line == "LEAVE_HOST" && i == host())
        {
            onHostLeft();
            return;
        }

        if (line == "START_GAME")
        {
            handleStartGame(i);
            return;
        }

        if (!started_)
        {
            c.send("REJECT GAME_NOT_STARTED");
            return;
        }

        if (decodeCommand(line) == CommandKind::Save)
        {
            handleSave(i);
            return;
        }

        handleAction(i, line);
    }

    void GameServer::handleName(int i, const std::string &line)
    {
        if (line.rfind("NAME ", 0) != 0)
        {
            reject(i, "NAME_REQUIRED");
            return;
        }

        const std::string name = sanitizeName(line.substr(5));
        if (name.empty())
        {
            reject(i, "INVALID_NAME");
            return;
        }

        if (started_)
            handleReconnect(i, name);
        else
            handleNewPlayer(i, name);
    }

    void GameServer::handleNewPlayer(int i, const std::string &name)
    {
        if (isNameTaken(name))
        {
            reject(i, "NAME_TAKEN");
            return;
        }

        Client &c = clients_[i];
        c.name = name;
        c.named = true;
        c.awaitingName = false;

        c.send(encode(buildWelcome(i, loadSave_)));
        broadcastLobby();
    }

    void GameServer::handleReconnect(int i, const std::string &name)
    {
        const int seat = findSeatByName(name);
        if (seat < 0 || (seat != i && clients_[seat].connected()))
        {
            reject(i, "RECONNECT_NOT_AVAILABLE");
            return;
        }

        // Déplace le socket accepté vers le siège réservé
        if (seat != i)
        {
            clients_[seat].fd = clients_[i].fd;
            clients_[seat].buf = std::move(clients_[i].buf);
            clients_[i].fd = -1;
            clients_[i].buf.clear();
        }

        Client &c = clients_[seat];
        c.name = name;
        c.named = true;
        c.awaitingName = false;
        c.disconnectedAt = {};

        c.send(encode(buildWelcome(seat, true)));
        sendSnapshot(c);

        ServerMsg back;
        back.type = MsgType::PlayerReturned;
        back.leftSeat = seat + 1;
        const std::string encoded = encode(back);
        for (int j = 0; j < cfg::MaxPlayers; ++j)
            if (j != seat && clients_[j].connected())
                clients_[j].send(encoded);
    }

    void GameServer::handleStartGame(int i)
    {
        Client &c = clients_[i];

        if (started_)
        {
            c.send("REJECT GAME_ALREADY_STARTED");
            return;
        }
        if (i != host())
        {
            c.send("REJECT NOT_HOST");
            return;
        }
        if (connectedCount() < 2)
        {
            c.send("REJECT NEED_TWO_PLAYERS");
            return;
        }

        compactSeats();
        hostSeat_ = 0;
        started_ = true;

        if (!loadSave_)
            game_ = std::make_unique<Game>(width_, height_, connectedCount());

        for (int z = 0; z < cfg::MaxPlayers; ++z)
            if (clients_[z].connected())
                clients_[z].send(encode(buildWelcome(z, loadSave_)));

        ServerMsg start;
        start.type = MsgType::Start;
        start.players = game_->playerCount();
        broadcast(encode(start));

        for (int z = 0; z < cfg::MaxPlayers; ++z)
            if (clients_[z].connected())
                sendSnapshot(clients_[z]);
    }

    void GameServer::handleSave(int i)
    {
        Client &c = clients_[i];

        if (i != host())
        {
            c.send("REJECT NOT_HOST");
            return;
        }

        std::vector<std::string> names;
        names.reserve(static_cast<std::size_t>(game_->playerCount()));
        for (int seat = 0; seat < game_->playerCount(); ++seat)
            names.push_back(clients_[seat].name);

        if (game_->saveToFile(savePath(), cfg::MaxPlayers, names))
            c.send("SAVED");
        else
            c.send("REJECT SAVE_FAILED");
    }

    void GameServer::handleAction(int i, const std::string &line)
    {
        Client &c = clients_[i];

        const auto action = decodeAction(line);
        if (!action)
        {
            c.send("REJECT 2");
            return;
        }

        const Player player = static_cast<Player>(i);
        if (game_->actingPlayer() != player || apply(*game_, *action) != Result::Ok)
        {
            c.send("REJECT 2");
            return;
        }

        ServerMsg m;
        m.type = MsgType::ActionMsg;
        m.actor = player;
        m.action = *action;

        const std::string encoded = encode(m);
        for (auto &client : clients_)
            if (client.connected())
                client.send(encoded);
    }

    int GameServer::connectedCount() const
    {
        int n = 0;
        for (int i = 0; i < cfg::MaxPlayers; ++i)
            n += clients_[i].connected() ? 1 : 0;
        return n;
    }

    int GameServer::host() const
    {
        if (started_)
            return hostSeat_;
        for (int i = 0; i < cfg::MaxPlayers; ++i)
            if (clients_[i].connected())
                return i;
        return -1;
    }

    bool GameServer::isNameTaken(const std::string &name) const
    {
        for (const auto &c : clients_)
            if (c.connected() && c.named && c.name == name)
                return true;
        return false;
    }

    int GameServer::findSeatByName(const std::string &name) const
    {
        for (int j = 0; j < game_->playerCount(); ++j)
            if (clients_[j].named && clients_[j].name == name)
                return j;
        return -1;
    }

    void GameServer::compactSeats()
    {
        Client compact[cfg::MaxPlayers];
        int next = 0;

        for (int old = 0; old < cfg::MaxPlayers; ++old)
            if (clients_[old].connected())
                compact[next++] = std::move(clients_[old]);

        for (int z = 0; z < cfg::MaxPlayers; ++z)
            clients_[z] = std::move(compact[z]);
    }

    void GameServer::broadcast(const std::string &msg)
    {
        for (int i = 0; i < cfg::MaxPlayers; ++i)
            if (clients_[i].connected())
                clients_[i].send(msg);
    }

    void GameServer::broadcastLobby()
    {
        ServerMsg m;
        m.type = MsgType::Lobby;

        const int hostIdx = host();
        for (int i = 0; i < cfg::MaxPlayers; ++i)
            if (clients_[i].connected())
                m.lobby.push_back({i + 1, clients_[i].name, i == hostIdx});

        broadcast(encode(m));
    }

    void GameServer::sendSnapshot(Client &client)
    {
        client.send(encode(buildSnapshot()));
    }

    ServerMsg GameServer::buildSnapshot() const
    {
        ServerMsg m;
        m.type = MsgType::Snapshot;
        m.width = width_;
        m.height = height_;
        m.players = game_->playerCount();
        m.phase = game_->phase();
        m.current = game_->current();
        m.relocating = game_->mustRelocatePlayer();
        m.placed = game_->placedThisTurn();
        m.winner = game_->winner() ? static_cast<int>(*game_->winner()) : -1;

        for (int p = 0; p < cfg::MaxPlayers; ++p)
            m.hp[p] = game_->hp(static_cast<Player>(p));

        m.cells.reserve(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_));
        for (int y = 0; y < height_; ++y)
            for (int x = 0; x < width_; ++x)
                m.cells.push_back(static_cast<int>(game_->board().get(x, y)));

        return m;
    }

    ServerMsg GameServer::buildWelcome(int seat, bool resumed) const
    {
        ServerMsg m;
        m.type = MsgType::Welcome;
        m.you = static_cast<Player>(seat);
        m.width = width_;
        m.height = height_;
        m.resumed = resumed;
        m.host = (seat == host());
        return m;
    }
}