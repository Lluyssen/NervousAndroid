#pragma once

#include <chrono>
#include <string>

namespace ng::server
{
    struct Client
    {
        int fd = -1;
        std::string buf;
        std::string name;
        bool named = false;
        bool awaitingName = false;
        std::chrono::steady_clock::time_point disconnectedAt{};

        bool connected() const { return fd >= 0; }
        bool hasDisconnectTime() const { return disconnectedAt.time_since_epoch().count() != 0; }

        // Envoie une ligne (ajoute '\n'). Ferme et marque la déconnexion en cas d'échec.
        void send(const std::string &line);

        // Ferme le socket et vide le buffer (ne touche pas à l'identité).
        void close();

        void resetIdentity();
    };
}