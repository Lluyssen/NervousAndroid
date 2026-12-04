cmake_minimum_required(VERSION 3.16)
project(NervousGame LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

# Bibliothèque commune
add_library(nervous_core
        core/Board.cpp
        core/rules/Rules_Geometry.cpp
        core/rules/Rules_Placement.cpp
        core/rules/Rules_Flood.cpp
        core/rules/Rules_Relocation.cpp
        core/game/Game.cpp
        core/game/Game_Legal.cpp
        core/game/Game_Turn.cpp
        core/game/Game_Save.cpp
        core/MctsAi.cpp
        reseau/Protocol.cpp
        reseau/NetClient.cpp
)
target_include_directories(nervous_core PUBLIC
        core
        core/rules
        core/game
        reseau
)

# Bibliothèque serveur (logique réseau découpée en modules)
add_library(nervous_server_lib
        reseau/Client.cpp
        reseau/Socket.cpp
        reseau/GameServer.cpp
)
target_include_directories(nervous_server_lib PUBLIC reseau)
target_link_libraries(nervous_server_lib PUBLIC nervous_core)

# Exécutable serveur
add_executable(nervous_server
        reseau/Server.cpp
)
target_link_libraries(nervous_server PRIVATE nervous_server_lib)

# Interface graphique SDL3
find_package(SDL3 REQUIRED)

add_executable(nervous_game
        src/main.cpp
        src/GameScreen.cpp
        src/GameScreen_Update.cpp
        src/GameScreen_Draw.cpp
        src/GameScreen_Input.cpp
        src/GameScreen_UI.cpp
        src/MenuScreen.cpp
        src/ServerProcess.cpp
)
target_include_directories(nervous_game PRIVATE src)
target_link_libraries(nervous_game PRIVATE nervous_core SDL3::SDL3)

# Tests
enable_testing()

add_executable(lobby_tests tests.cpp)
target_link_libraries(lobby_tests PRIVATE nervous_core Threads::Threads)

# S'assure que le serveur est compilé avant les tests
add_dependencies(lobby_tests nervous_server)
add_dependencies(nervous_game nervous_server)

# Passe le chemin de l'exécutable serveur comme argument à tests.cpp
add_test(
        NAME lobby_tests
        COMMAND lobby_tests $<TARGET_FILE:nervous_server>
)

# Avertissements et optimisation en Release
function(enable_project_flags target)
    target_compile_options(${target} PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall>
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wextra>
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wpedantic>
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wshadow>
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wconversion>
        $<$<CXX_COMPILER_ID:MSVC>:/W4>

        $<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:GNU,Clang,AppleClang>>:-O2>
        $<$<AND:$<CONFIG:Release>,$<CXX_COMPILER_ID:MSVC>>:/O2>
    )
endfunction()

enable_project_flags(nervous_core)
enable_project_flags(nervous_server_lib)
enable_project_flags(nervous_server)
enable_project_flags(nervous_game)
enable_project_flags(lobby_tests)