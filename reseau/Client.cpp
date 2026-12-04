#include "Client.h"

#include <sys/socket.h>
#include <unistd.h>

namespace ng::server
{
    void Client::send(const std::string &line)
    {
        if (fd < 0)
            return;

        const std::string data = line + "\n";
        std::size_t sent = 0;

        while (sent < data.size())
        {
            const ssize_t n = ::send(fd, data.data() + sent, data.size() - sent, MSG_NOSIGNAL);
            if (n <= 0)
            {
                close();
                disconnectedAt = std::chrono::steady_clock::now();
                return;
            }
            sent += static_cast<std::size_t>(n);
        }
    }

    void Client::close()
    {
        if (fd >= 0)
            ::close(fd);
        fd = -1;
        buf.clear();
    }

    void Client::resetIdentity()
    {
        name.clear();
        named = false;
        awaitingName = false;
        disconnectedAt = {};
    }
}