#include "GameServer.h"

#include <signal.h>

#include <cstdlib>
#include <string>

int main(int argc, char **argv)
{
    const int port = argc > 1 ? std::atoi(argv[1]) : 5000;
    const int width = argc > 2 ? std::atoi(argv[2]) : 20;
    const int height = argc > 3 ? std::atoi(argv[3]) : 20;
    const bool loadSave = argc > 4 && std::string(argv[4]) == "LOAD";

    signal(SIGPIPE, SIG_IGN);

    ng::server::GameServer server(port, width, height, loadSave);
    if (!server.init())
        return 1;

    server.run();
    return 0;
}