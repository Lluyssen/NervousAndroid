#pragma once

#include <string>

namespace ng::server
{
    // Crée un socket d'écoute TCP. Retourne -1 en cas d'erreur.
    int createListener(int port, int backlog);

    // Nettoie un pseudo : alphanumérique, '_' et '-', 16 caractères max.
    std::string sanitizeName(const std::string &raw);
}