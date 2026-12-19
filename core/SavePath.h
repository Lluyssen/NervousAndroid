#pragma once

// Emplacement du fichier de sauvegarde, partagé par le jeu et le serveur.
// - Linux/Android : "save.txt" dans le dossier courant (comportement d'origine).
// - Windows : %APPDATA%\NervousGame\save.txt, car le dossier du jeu peut être
//   en lecture seule (Program Files). Repli sur "save.txt" si APPDATA est absent.
// Les chemins sont manipulés en UTF-8 ; toFsPath() les convertit pour les flux,
// ce qui gère les noms d'utilisateur Windows accentués.

#include <filesystem>
#include <string>

#ifdef _WIN32
#include <cstdlib>
#include <system_error>
#endif

namespace ng
{
    inline std::filesystem::path toFsPath(const std::string &utf8)
    {
        return std::filesystem::u8path(utf8);
    }

    inline std::string savePath()
    {
#ifdef _WIN32
        wchar_t *appdata = nullptr;
        std::size_t len = 0;
        if (_wdupenv_s(&appdata, &len, L"APPDATA") == 0 && appdata && *appdata)
        {
            const std::filesystem::path dir = std::filesystem::path(appdata) / L"NervousGame";
            std::free(appdata);
            std::error_code ec;
            std::filesystem::create_directories(dir, ec);
            if (!ec)
            {
                const auto u8 = (dir / L"save.txt").u8string();
                return std::string(u8.begin(), u8.end());
            }
        }
        else
            std::free(appdata);
#endif
        return "save.txt";
    }
}
