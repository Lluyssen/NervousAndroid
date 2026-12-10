#include "Protocol.h"
#include <arpa/inet.h>
#include <chrono>
#include <cerrno>
#include <csignal>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <poll.h>
#include <stdexcept>
#include <string>
#include <sys/socket.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace ng;
using namespace ng::net;

namespace
{
    void check(bool ok, const std::string &what)
    {
        if (!ok)
            throw std::runtime_error(what);
    }

    struct Peer
    {
        int fd = -1;
        std::string buf;
        int lastConnectErrno = 0;
        ~Peer() { closePeer(); }
        void closePeer()
        {
            if (fd >= 0)
                ::close(fd);
            fd = -1;
        }
        bool connectTo(int port)
        {
            sockaddr_in a{};
            a.sin_family = AF_INET;
            a.sin_port = htons(static_cast<unsigned short>(port));
            a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
            do
            {
                fd = ::socket(AF_INET, SOCK_STREAM, 0);
                if (fd < 0)
                {
                    lastConnectErrno = errno;
                    return false;
                }
                if (::connect(fd, reinterpret_cast<sockaddr *>(&a), sizeof(a)) == 0)
                {
                    lastConnectErrno = 0;
                    return true;
                }
                lastConnectErrno = errno;
                closePeer();
                if (lastConnectErrno != ECONNREFUSED && lastConnectErrno != EINTR)
                    return false;
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            } while (std::chrono::steady_clock::now() < deadline);
            return false;
        }
        void sendLine(const std::string &text)
        {
            check(fd >= 0, "socket client ferme avant envoi");
            const std::string wire = text + "\n";
            size_t off = 0;
            while (off < wire.size())
            {
                const ssize_t n = ::send(fd, wire.data() + off, wire.size() - off, MSG_NOSIGNAL);
                if (n < 0 && errno == EINTR)
                    continue;
                check(n > 0, "echec envoi socket");
                off += static_cast<size_t>(n);
            }
        }
        std::string readLine(int timeoutMs = 2500)
        {
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
            for (;;)
            {
                const size_t end = buf.find('\n');
                if (end != std::string::npos)
                {
                    std::string line = buf.substr(0, end);
                    buf.erase(0, end + 1);
                    if (!line.empty() && line.back() == '\r')
                        line.pop_back();
                    return line;
                }
                auto now = std::chrono::steady_clock::now();
                if (now >= deadline)
                    return {};
                const auto remain = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
                pollfd p{fd, POLLIN, 0};
                int ready;
                do
                {
                    ready = ::poll(&p, 1, static_cast<int>(remain));
                } while (ready < 0 && errno == EINTR);
                if (ready <= 0)
                    return {};
                char bytes[1024];
                const ssize_t n = ::recv(fd, bytes, sizeof(bytes), 0);
                if (n <= 0)
                    return {};
                buf.append(bytes, static_cast<size_t>(n));
            }
        }
        ServerMsg readMessage(MsgType expected)
        {
            const std::string line = readLine();
            auto msg = decodeServerMsg(line);
            check(msg.has_value(), "message serveur invalide ou absent: '" + line + "'");
            check(msg->type == expected, "type inattendu, ligne: '" + line + "'");
            return *msg;
        }
    };

    struct ServerProcess
    {
        pid_t pid = -1;
        int port;
        std::string executable;
        ServerProcess(int p, const std::string &serverExecutable) : port(p), executable(serverExecutable)
        {
            pid = fork();
            check(pid >= 0, "fork du serveur echoue");
            if (pid == 0)
            {
                const std::string ps = std::to_string(port);
                execl(executable.c_str(), executable.c_str(), ps.c_str(), "20", "20", static_cast<char *>(nullptr));
                const int execError = errno;
                ::dprintf(STDERR_FILENO, "ERREUR exec serveur '%s': errno = %d (%s)\n", executable.c_str(), execError, std::strerror(execError));
                _exit(127);
            }
        }
        ~ServerProcess()
        {
            if (pid > 0)
            {
                kill(pid, SIGTERM);
                int status = 0;
                waitpid(pid, &status, 0);
            }
        }
        std::string childExitStatus()
        {
            if (pid <= 0)
                return "processus enfant deja recupere";
            int status = 0;
            pid_t result;
            while (result < 0 && errno == EINTR)
                result = ::waitpid(pid, &status, WNOHANG);
            if (result == 0)
                return "enfant toujours actif (pid = " + std::to_string(pid) + ")";
            if (result < 0)
                return "waitpid a echoue: " + std::string(std::strerror(errno));
            pid = -1;
            if (WIFEXITED(status))
                return "enfant termine avec code " + std::to_string(WEXITSTATUS(status));
            if (WIFSIGNALED(status))
                return "enfant tue par le signal " + std::to_string(WTERMSIG(status));
            return "enfant termine avec statut brut " + std::to_string(status);
        }
        void ready()
        {
            // Une requete volontairement invalide confirme que le serveur traite
            // les messages, puis le serveur ferme le socket sans modifier le lobby.
            Peer probe;
            if (probe.connectTo(port))
            {
                probe.sendLine("READY_PROBE");
                check(probe.readLine() == "REJECT NAME_REQUIRED", "reponse invalide a la sonde de disponibilite");
                return;
            }

            int status = 0;
            pid_t result;
            do
            {
                result = ::waitpid(pid, &status, WNOHANG);
            } while (result < 0 && errno == EINTR);
            if (result == pid)
            {
                pid = -1;
                std::string exit;
                if (WIFEXITED(status))
                    exit = "code " + std::to_string(WEXITSTATUS(status));
                else if (WIFSIGNALED(status))
                    exit = "signal " + std::to_string(WTERMSIG(status));
                else
                    exit = "statut brut " + std::to_string(status);
                throw std::runtime_error("serveur non disponible: exec = '" + executable + "', port = " + std::to_string(port) + ", enfant termine avec " + exit);
            }
            if (result < 0)
                throw std::runtime_error("serveur non disponible: waitpid a echoue: " + std::string(std::strerror(errno)));
            throw std::runtime_error("serveur non disponible: exec = '" + executable + "', port = " + std::to_string(port) + ", errno connect = " + std::to_string(probe.lastConnectErrno) + " (" + std::strerror(probe.lastConnectErrno) + ")");
        }
    };

    std::vector<LobbyEntry> join(Peer &p, int port, const std::string &name)
    {
        check(p.connectTo(port), "connexion refusee pour " + name);
        p.sendLine("NAME " + name);
        p.readMessage(MsgType::Welcome);
        const auto lobby = p.readMessage(MsgType::Lobby);
        check(!lobby.lobby.empty(), "lobby vide apres NAME");
        return lobby.lobby;
    }
    std::vector<LobbyEntry> readLobby(Peer &p)
    {
        return p.readMessage(MsgType::Lobby).lobby;
    }
    void expectStarted(Peer &p, int players)
    {
        const auto welcome = p.readMessage(MsgType::Welcome);
        const auto start = p.readMessage(MsgType::Start);
        check(start.players == players, "nombre de joueurs START incorrect");
        const auto snapshot = p.readMessage(MsgType::Snapshot);
        check(snapshot.players == players, "nombre de joueurs SNAPSHOT incorrect");
        check(snapshot.width == welcome.width && snapshot.height == welcome.height, "dimensions SNAPSHOT differentes de WELCOME");
    }
    void scenarioStart(int players, int basePort, const std::string &serverExecutable)
    {
        ServerProcess server(basePort + players, serverExecutable);
        server.ready();
        std::vector<Peer> peers(static_cast<size_t>(players));
        const char *names[] = {"Ada", "Bob", "Cy", "Dee"};
        for (int i = 0; i < players; ++i)
        {
            join(peers[static_cast<size_t>(i)], server.port, names[i]);
            for (int prior = 0; prior < i; ++prior)
                (void)readLobby(peers[static_cast<size_t>(prior)]);
        }
        peers[0].sendLine("START_GAME");
        for (auto &p : peers)
            expectStarted(p, players);
    }
}

int main(int argc, char **argv)
{
    try
    {
        const std::filesystem::path testExecutable = std::filesystem::absolute(argv[0]);
        const std::filesystem::path testDirectory = testExecutable.parent_path();
        std::filesystem::path serverPath = argc > 1 ? std::filesystem::path(argv[1]) : testDirectory / "nervous_server";
        if (serverPath.is_relative())
        {
            const std::filesystem::path fromWorkingDirectory = std::filesystem::absolute(serverPath);
            std::error_code ec;
            if (std::filesystem::exists(fromWorkingDirectory, ec) && !ec)
                serverPath = fromWorkingDirectory;
            else
            {
                const std::filesystem::path besideTests = testDirectory / serverPath.filename();
                ec.clear();
                if (std::filesystem::exists(besideTests, ec) && !ec)
                    serverPath = std::filesystem::absolute(besideTests);
                else
                    serverPath = fromWorkingDirectory;
            }
        }
        const std::string serverExecutable = serverPath.lexically_normal().string();
        constexpr int port = 5599;
        {
            ServerProcess server(port, serverExecutable);
            server.ready();
            Peer p1, p2, p3;
            const auto only = join(p1, port, "Ada");
            check(only.size() == 1 && only[0].seat == 1 && only[0].name == "Ada" && only[0].host, "liste lobby joueur unique incorrecte");
            std::cout << "PASS socket_join_one\n";
            join(p2, port, "Bob");
            (void)readLobby(p1);
            join(p3, port, "Cy");
            (void)readLobby(p1);
            (void)readLobby(p2);

            Peer duplicate;
            check(duplicate.connectTo(port), "connexion duplicata impossible");
            duplicate.sendLine("NAME Bob");
            check(duplicate.readLine() == "REJECT NAME_TAKEN", "nom duplique non refuse");
            std::cout << "PASS socket_duplicate_name_rejected\n";

            p1.closePeer();
            const auto lobby2 = readLobby(p2);
            check(lobby2.size() == 2, "liste lobby apres depart hote incorrecte");
            check(lobby2[0].seat == 2 && lobby2[0].name == "Bob" && lobby2[0].host, "hote non reattribue apres depart");
            check(lobby2[1].name == "Cy" && !lobby2[1].host, "liste des presents incorrecte");
            const auto lobby3 = readLobby(p3);
            check(lobby3.size() == 2 && lobby3[0].host, "mise a jour lobby non diffusee a tous");
            std::cout << "PASS socket_lobby_depart_and_host_reassignment\n";
        }
        {
            ServerProcess server(port + 1, serverExecutable);
            server.ready();
            Peer a, b;
            join(a, server.port, "Host");
            join(b, server.port, "Guest");
            (void)readLobby(a);
            b.sendLine("START_GAME");
            check(b.readLine() == "REJECT NOT_HOST", "un non-hote a pu lancer la partie");
            std::cout << "PASS socket_non_host_cannot_start\n";
            a.sendLine("START_GAME");
            expectStarted(a, 2);
            expectStarted(b, 2);
            std::cout << "PASS socket_start_two_1v1\n";
        }
        scenarioStart(3, port + 10, serverExecutable);
        std::cout << "PASS socket_start_three\n";
        {
            ServerProcess server(port + 14, serverExecutable);
            server.ready();
            std::vector<Peer> p(5);
            const char *names[] = {"A", "B", "C", "D"};
            std::vector<LobbyEntry> fourPlayerLobby;
            for (int i = 0; i < 4; ++i)
            {
                const auto currentLobby = join(p[static_cast<size_t>(i)], server.port, names[i]);
                if (i == 3)
                    fourPlayerLobby = currentLobby;
                for (int prior = 0; prior < i; ++prior)
                    (void)readLobby(p[static_cast<size_t>(prior)]);
            }
            check(p[4].connectTo(server.port), "connexion du cinquieme impossible");
            check(p[4].readLine() == "REJECT LOBBY_FULL", "5e joueur non refuse explicitement");
            check(fourPlayerLobby.size() == 4 && fourPlayerLobby[0].host &&
                      fourPlayerLobby[3].name == "D",
                  "liste des quatre joueurs incorrecte");
            std::cout << "PASS socket_join_four_and_reject_five\n";
            p[0].sendLine("START_GAME");
            for (int i = 0; i < 4; ++i)
                expectStarted(p[static_cast<size_t>(i)], 4);
            std::cout << "PASS socket_start_four\n";
            p[0].closePeer();
            // Le siège 1 est l'hôte après le démarrage. Sa fermeture arrête
            // le serveur et notifie les trois autres joueurs avec HOST_LEFT.
            for (int i = 1; i < 4; ++i)
                (void)p[static_cast<size_t>(i)].readMessage(MsgType::HostLeft);
            std::cout << "PASS socket_depart_hote_en_partie_annonce\n";
        }
        {
            Game g(20, 20, 3);
            check(g.playerCount() == 3 && g.aliveCount() == 3 && g.current() == Player::One, "moteur 3 joueurs initialisation invalide");
            std::cout << "PASS engine_three_player_initial_state\n";
        }
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << "FAIL " << e.what() << '\n';
        return 1;
    }
}
