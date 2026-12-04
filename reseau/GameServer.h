#pragma once

#include "Client.h"
#include "ServerConfig.h"
#include "Protocol.h"

#include <memory>
#include <string>

namespace ng::server
{
    class GameServer
    {
    public:
        GameServer(int port, int width, int height, bool loadSave);
        ~GameServer();

        GameServer(const GameServer &) = delete;
        GameServer &operator=(const GameServer &) = delete;

        // Initialise le jeu et le socket d'écoute. false si erreur.
        bool init();

        // Boucle principale (bloquante).
        void run();

    private:
        //  État
        int port_;
        int width_;
        int height_;
        bool loadSave_;
        int listenFd_ = -1;
        bool started_ = false;
        bool shuttingDown_ = false;
        int hostSeat_ = -1;
        std::unique_ptr<Game> game_;
        Client clients_[cfg::MaxSlots];

        //  Boucle réseau
        void acceptNewClient();
        void readFromClient(int i);
        void processLine(int i, const std::string &line);
        void checkReconnectTimeouts();

        //  Connexions
        void onDisconnect(int i);
        void onHostLeft();
        void reject(int i, const std::string &reason);
        void shutdown();

        //  Handlers de commandes
        void handleName(int i, const std::string &line);
        void handleNewPlayer(int i, const std::string &name);
        void handleReconnect(int i, const std::string &name);
        void handleStartGame(int i);
        void handleSave(int i);
        void handleAction(int i, const std::string &line);

        //  Helpers
        int connectedCount() const;
        int host() const;
        bool isNameTaken(const std::string &name) const;
        int findSeatByName(const std::string &name) const;
        void compactSeats();

        void broadcast(const std::string &msg);
        void broadcastLobby();
        void sendSnapshot(Client &client);

        ng::net::ServerMsg buildSnapshot() const;
        ng::net::ServerMsg buildWelcome(int seat, bool resumed) const;
    };
}