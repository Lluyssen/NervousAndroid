cmake_minimum_required(VERSION 3.16)
project(NervousGame LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

# --- Windows ---------------------------------------------------------------
# Runtime MSVC statique (/MT) : les .exe ne dépendent pas du VC++ Redistributable.
# Doit être défini avant la création des cibles (y compris celles de SDL3).
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options(/utf-8) # sources en UTF-8 (commentaires accentués)
endif()

# SDL3 : par défaut, la version installée sur le système (comportement d'origine).
# Sous Windows, SDL3 est téléchargé et lié en statique : un .exe autonome sans DLL.
# Commit figé = celui du sous-module SDL de ce dépôt (même version qu'en développement).
if(WIN32)
    set(NERVOUS_FETCH_SDL3_DEFAULT ON)
else()
    set(NERVOUS_FETCH_SDL3_DEFAULT OFF)
endif()
option(NERVOUS_FETCH_SDL3 "Telecharger SDL3 et le lier en statique" ${NERVOUS_FETCH_SDL3_DEFAULT})
set(NERVOUS_SDL3_COMMIT "4ff527aae587840d7d707f166d72e63d330caf85" CACHE STRING "Commit SDL3 utilise avec NERVOUS_FETCH_SDL3")
set(NERVOUS_SDL3_SHA256 "bc451d78d19886b94792b9dd4faee5067594afe48fd39216f795c2e28f14c26c" CACHE STRING "SHA-256 de l'archive SDL3 (vide pour ne pas verifier)")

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
if(WIN32)
    target_link_libraries(nervous_core PUBLIC ws2_32) # Winsock 2
endif()

# Exécutable serveur
add_executable(nervous_server
        reseau/Server.cpp
)
target_link_libraries(nervous_server PRIVATE nervous_server_lib)

# Interface graphique SDL3
if(NERVOUS_FETCH_SDL3)
    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW) # horodatage des fichiers extraits = date d'extraction
    endif()
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_TESTS OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
    if(NERVOUS_SDL3_SHA256)
        set(_nervous_sdl_hash URL_HASH SHA256=${NERVOUS_SDL3_SHA256})
    endif()
    FetchContent_Declare(SDL3
        URL https://github.com/libsdl-org/SDL/archive/${NERVOUS_SDL3_COMMIT}.tar.gz
        ${_nervous_sdl_hash}
    )
    FetchContent_MakeAvailable(SDL3)
    set(NERVOUS_SDL3_TARGET SDL3::SDL3-static)
else()
    find_package(SDL3 REQUIRED)
    set(NERVOUS_SDL3_TARGET SDL3::SDL3)
endif()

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
target_link_libraries(nervous_game PRIVATE nervous_core ${NERVOUS_SDL3_TARGET})
if(WIN32)
    # Application fenêtrée (pas de console au double-clic), point d'entrée main() conservé.
    set_target_properties(nervous_game PROPERTIES WIN32_EXECUTABLE TRUE)
    if(MSVC)
        target_link_options(nervous_game PRIVATE /ENTRY:mainCRTStartup)
    endif()
endif()

add_dependencies(nervous_game nervous_server)

# Tests (POSIX : fork/waitpid) : non compilés sous Windows
if(NOT WIN32)
enable_testing()

add_executable(lobby_tests tests.cpp)
target_link_libraries(lobby_tests PRIVATE nervous_core Threads::Threads)

# S'assure que le serveur est compilé avant les tests
add_dependencies(lobby_tests nervous_server)

# Passe le chemin de l'exécutable serveur comme argument à tests.cpp
add_test(
        NAME lobby_tests
        COMMAND lobby_tests $<TARGET_FILE:nervous_server>
)
endif()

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
if(TARGET lobby_tests)
    enable_project_flags(lobby_tests)
endif()