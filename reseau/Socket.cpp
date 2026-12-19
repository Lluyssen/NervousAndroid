#include "Socket.h"
#include "ServerConfig.h"

#include "NetCompat.h"

#include <cctype>

namespace ng::server
{
    int createListener(int port, int backlog)
    {
        if (!net::netInit())
            return -1;

        const int fd = net::sockOpen(AF_INET, SOCK_STREAM, 0);
        if (fd < 0)
            return -1;

#ifndef _WIN32
        // Sous Windows, SO_REUSEADDR permettrait à deux serveurs de partager le port :
        // il n'y est pas utile (pas de blocage TIME_WAIT au bind), on ne l'active pas.
        const int one = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
#endif

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_port = htons(static_cast<unsigned short>(port));

        if (bind(net::sockToNativeFd(fd), reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0 ||
            listen(net::sockToNativeFd(fd), backlog) != 0)
        {
            net::sockClose(fd);
            return -1;
        }
        return fd;
    }

    std::string sanitizeName(const std::string &raw)
    {
        std::string result;
        for (unsigned char c : raw)
        {
            if (result.size() >= cfg::MaxNameLen)
                break;
            if (std::isalnum(c) || c == '_' || c == '-')
                result += static_cast<char>(c);
        }
        return result;
    }
}