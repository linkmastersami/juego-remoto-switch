// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games, based on OQB Remote Play (OH! QUÉ BACÁN) and NX Remote Play (ElectroTamp).
// Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

// The list of files of the newest version, and putting a downloaded file in its place. No console calls: pruebas/ runs it on a PC.
//
//     LMG-ACTUALIZACION 1
//     version 2 1.0.1
//     app <sha256> <bytes> <remote path>
//     archivo <sha256> <bytes> <remote path> <path on the SD card> <1: needs a console restart>
namespace Manifiesto
{
struct Archivo
{
    std::string sha, remoto, destino; // destino is empty for the app itself: it goes wherever the running app is
    uint64_t bytes = 0;
    bool reiniciar = false;
};
struct Lista
{
    int numero = 0;
    std::string nombre;
    std::vector<Archivo> archivos;
};
constexpr uint64_t MaxBytes = 64ull * 1024 * 1024;

inline bool RutaLimpia(const std::string &s)
{
    if (s.empty() || s.size() > 200 || s.front() == '/' || s.back() == '/' || s.find("..") != std::string::npos || s.find("//") != std::string::npos)
        return false;
    return s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-/") == std::string::npos;
}
// An update may only write this app's own files.
inline bool DestinoPermitido(const std::string &s)
{
    static const char *const allowed[] = {"switch/.overlays/Juego-Remoto-LMG.ovl", "atmosphere/contents/4E5852656D6F7465/exefs.nsp",
                                          "atmosphere/contents/4E5852656D4D656D/exefs.nsp"};
    for (const char *path : allowed)
        if (s == path)
            return true;
    return false;
}
inline bool Leer(const std::string &texto, Lista &out)
{
    out = {};
    std::istringstream lines(texto);
    std::string line;
    bool first = true, app = false;
    while (std::getline(lines, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        std::istringstream in(line);
        std::string kind;
        if (!(in >> kind))
            continue;
        if (first)
        {
            int format = 0;
            if (kind != "LMG-ACTUALIZACION" || !(in >> format) || format != 1)
                return false;
            first = false;
        }
        else if (kind == "version")
        {
            if (!(in >> out.numero >> out.nombre) || out.numero < 1 || out.nombre.size() > 20 || !RutaLimpia(out.nombre))
                return false;
        }
        else if (kind == "app" || kind == "archivo")
        {
            Archivo file;
            if (!(in >> file.sha >> file.bytes >> file.remoto) || file.sha.size() != 64 ||
                file.sha.find_first_not_of("0123456789abcdef") != std::string::npos || !file.bytes || file.bytes > MaxBytes || !RutaLimpia(file.remoto))
                return false;
            if (kind == "archivo")
            {
                int restart = 0;
                if (!(in >> file.destino >> restart) || !DestinoPermitido(file.destino))
                    return false;
                file.reiniciar = restart != 0;
            }
            else if (app)
                return false;
            else
                app = true;
            out.archivos.push_back(file);
        }
        // Any other line is for a later version of the app.
    }
    return !first && out.numero > 0 && app;
}

inline bool Existe(const std::string &path)
{
    FILE *file = std::fopen(path.c_str(), "rb");
    if (file)
        std::fclose(file);
    return file != nullptr;
}
// nuevo takes the place of actual, which is kept next to it as .anterior. If anything fails, actual stays (or comes back).
inline bool Colocar(const std::string &nuevo, const std::string &actual)
{
    const std::string anterior = actual + ".anterior";
    if (!Existe(nuevo))
        return false;
    const bool had = Existe(actual);
    if (had)
    {
        std::remove(anterior.c_str());
        if (std::rename(actual.c_str(), anterior.c_str()) != 0)
            return false;
    }
    if (std::rename(nuevo.c_str(), actual.c_str()) == 0)
        return true;
    if (had)
        std::rename(anterior.c_str(), actual.c_str());
    return false;
}
} // namespace Manifiesto
