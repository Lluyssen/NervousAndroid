#include "Socket.h"
#include "ServerConfig.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cctype>

namespace ng::server
{
    int createListener(int port, int backlog)
    {
        const int fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0)
            return -1;

        const int one = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_port = htons(static_cast<unsigned short>(port));

        if (bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0 ||
            listen(fd, backlog) != 0)
        {
            ::close(fd);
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