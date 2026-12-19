#pragma once

// Couche de compatibilité sockets POSIX / Winsock.
// Sous Linux/Android, chaque fonction appelle exactement l'appel système d'origine :
// le comportement est inchangé. Sous Windows, elle passe par Winsock 2 (ws2_32).
//
// Les descripteurs restent stockés dans un `int` (comme avant) : sous Windows, un
// SOCKET invalide (INVALID_SOCKET) est converti en -1, et les handles de socket
// réels tiennent dans un int en pratique.

#include <cstddef>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace ng::net
{
#ifdef _WIN32
    using SockSize = int;
    using SockLen = int;

    // Winsock doit être initialisé une fois par processus avant tout appel socket.
    inline bool netInit()
    {
        struct WsaGuard
        {
            bool ok = false;
            WsaGuard()
            {
                WSADATA data{};
                ok = WSAStartup(MAKEWORD(2, 2), &data) == 0;
            }
            ~WsaGuard()
            {
                if (ok)
                    WSACleanup();
            }
        };
        static WsaGuard guard;
        return guard.ok;
    }

    inline int sockFromNative(SOCKET s) { return s == INVALID_SOCKET ? -1 : static_cast<int>(s); }
    inline SOCKET sockToNativeFd(int fd) { return fd < 0 ? INVALID_SOCKET : static_cast<SOCKET>(fd); }

    inline int sockOpen(int family, int type, int protocol) { return sockFromNative(::socket(family, type, protocol)); }
    inline int sockAccept(int fd) { return sockFromNative(::accept(sockToNativeFd(fd), nullptr, nullptr)); }
    inline int sockClose(int fd) { return ::closesocket(sockToNativeFd(fd)); }
    inline SockSize sockSend(int fd, const char *data, std::size_t len)
    {
        return ::send(sockToNativeFd(fd), data, static_cast<int>(len), 0);
    }
    inline SockSize sockRecv(int fd, char *data, std::size_t len)
    {
        return ::recv(sockToNativeFd(fd), data, static_cast<int>(len), 0);
    }
    inline bool setNonBlocking(int fd)
    {
        u_long mode = 1;
        return ::ioctlsocket(sockToNativeFd(fd), FIONBIO, &mode) == 0;
    }
    inline int sockLastError() { return ::WSAGetLastError(); }
    inline bool sockWouldBlock(int err) { return err == WSAEWOULDBLOCK; }
    inline bool sockInterrupted(int err) { return err == WSAEINTR; }

    using PollFd = WSAPOLLFD;
    // Un fd négatif (INVALID_SOCKET) est ignoré par WSAPoll, comme par poll().
    inline PollFd makePollFd(int fd, short events) { return PollFd{sockToNativeFd(fd), events, 0}; }
    inline int sockPoll(PollFd *fds, std::size_t count, int timeoutMs)
    {
        return ::WSAPoll(fds, static_cast<ULONG>(count), timeoutMs);
    }
#else
    using SockSize = ssize_t;
    using SockLen = socklen_t;

    inline bool netInit() { return true; }
    inline int sockToNativeFd(int fd) { return fd; }

    inline int sockOpen(int family, int type, int protocol) { return ::socket(family, type, protocol); }
    inline int sockAccept(int fd) { return ::accept(fd, nullptr, nullptr); }
    inline int sockClose(int fd) { return ::close(fd); }
    inline SockSize sockSend(int fd, const char *data, std::size_t len) { return ::send(fd, data, len, MSG_NOSIGNAL); }
    inline SockSize sockRecv(int fd, char *data, std::size_t len) { return ::recv(fd, data, len, 0); }
    inline bool setNonBlocking(int fd)
    {
        const int flags = ::fcntl(fd, F_GETFL, 0);
        return ::fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
    }
    inline int sockLastError() { return errno; }
    inline bool sockWouldBlock(int err) { return err == EAGAIN || err == EWOULDBLOCK; }
    inline bool sockInterrupted(int err) { return err == EINTR; }

    using PollFd = pollfd;
    inline PollFd makePollFd(int fd, short events) { return PollFd{fd, events, 0}; }
    inline int sockPoll(PollFd *fds, std::size_t count, int timeoutMs)
    {
        return ::poll(fds, static_cast<nfds_t>(count), timeoutMs);
    }
#endif
}
