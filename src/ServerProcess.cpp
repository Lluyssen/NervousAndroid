#include "ServerProcess.h"

#include <SDL3/SDL.h>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <csignal>
#include <cstdlib>
#include <cerrno>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace
{
    std::string serverPath()
    {
        const char *base = SDL_GetBasePath(); // dossier de l'exécutable, avec '/' ou '\' final
        std::string dir = base ? base : "";
#ifdef _WIN32
        return dir + "nervous_server.exe";
#else
        return dir + "nervous_server";
#endif
    }
} // namespace

ServerProcess::~ServerProcess() { stop(); }

bool ServerProcess::running() const
{
#ifdef _WIN32
    return process_ != nullptr;
#else
    return pid_ > 0;
#endif
}

#ifdef _WIN32

bool ServerProcess::start(int port, int width, int height, bool loadSave)
{
    stop();
    std::string cmd = "\"" + serverPath() + "\" " + std::to_string(port) + " " +
                      std::to_string(width) + " " + std::to_string(height) + (loadSave ? " LOAD" : "");
    // SDL_GetBasePath renvoie de l'UTF-8 : conversion propre (dossiers accentués acceptés).
    const int wlen = MultiByteToWideChar(CP_UTF8, 0, cmd.c_str(), -1, nullptr, 0);
    if (wlen <= 0)
        return false;
    std::wstring wcmd(static_cast<std::size_t>(wlen), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, cmd.c_str(), -1, wcmd.data(), wlen);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    BOOL ok = CreateProcessW(nullptr, wcmd.data(), nullptr, nullptr, FALSE,                              CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    if (!ok)
        return false;
    process_ = pi.hProcess;
    thread_ = pi.hThread;
    return true;
}

void ServerProcess::stop()
{
    if (process_)
    {
        if (WaitForSingleObject(static_cast<HANDLE>(process_), 500) == WAIT_TIMEOUT)
        {
            TerminateProcess(static_cast<HANDLE>(process_), 0);
            WaitForSingleObject(static_cast<HANDLE>(process_), 2000);
        }
        CloseHandle(static_cast<HANDLE>(process_));
        process_ = nullptr;
    }
    if (thread_)
    {
        CloseHandle(static_cast<HANDLE>(thread_));
        thread_ = nullptr;
    }
}

#else

bool ServerProcess::start(int port, int width, int height, bool loadSave)
{
    stop();
    const std::string path = serverPath();
    const std::string p = std::to_string(port);
    const std::string w = std::to_string(width);
    const std::string h = std::to_string(height);
    const std::string load = "LOAD";

    pid_t pid = fork();
    if (pid < 0)
        return false;
    if (pid == 0)
    {
        if (loadSave)
            execl(path.c_str(), path.c_str(), p.c_str(), w.c_str(), h.c_str(), load.c_str(), static_cast<char *>(nullptr));
        else
            execl(path.c_str(), path.c_str(), p.c_str(), w.c_str(), h.c_str(), static_cast<char *>(nullptr));
        _exit(1); // execl n'a échoué
    }
    pid_ = pid;
    return true;
}

void ServerProcess::stop()
{
    if (pid_ > 0)
    {
        int status = 0;
        bool exited = false;
        for (int attempt = 0; attempt < 50; ++attempt)
        {
            const pid_t result = waitpid(pid_, &status, WNOHANG);
            if (result == pid_ || (result < 0 && errno != EINTR)) { exited = true; break; }
            SDL_Delay(10);
        }
        if (!exited)
        {
            kill(pid_, SIGTERM);
            while (waitpid(pid_, &status, 0) < 0 && errno == EINTR) {}
        }
        pid_ = -1;
    }
}

#endif