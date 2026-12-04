#pragma once
#include <string>

class ServerProcess
{
public:
    ServerProcess() = default;
    ~ServerProcess();

    ServerProcess(const ServerProcess &) = delete;
    ServerProcess &operator=(const ServerProcess &) = delete;

    // Lance nervous_server à côté de l'exécutable courant.
    bool start(int port, int width, int height, bool loadSave = false);
    // Arrête le serveur lancé (sans effet s'il n'est pas actif).
    void stop();
    bool running() const;

private:
#ifdef _WIN32
    void *process_ = nullptr; // HANDLE
    void *thread_ = nullptr;  // HANDLE
#else
    int pid_ = -1;
#endif
};