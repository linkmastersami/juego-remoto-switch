// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games. Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// What the echoes say about the way between two consoles. Nothing here belongs to the Switch: pruebas/medida.cpp runs it.
namespace Medida
{
struct Eco
{
    int64_t salio = 0, volvio = 0; // microseconds; volvio 0 = it never came back
};
enum class Nota
{
    SinDatos,
    Buena,
    Regular,
    Mala
};
struct Resultado
{
    int mandados = 0, perdidos = 0;
    // milliseconds, there and back
    double minimo = 0, medio = 0, p95 = 0, p99 = 0, peor = 0;
    double brinco = 0; // how much it changes from one packet to the next
    double hueco = 0;  // the longest time without anything arriving
    Nota nota = Nota::SinDatos;
    double Perdida() const { return mandados ? 100.0 * perdidos / mandados : 0; }
    double Ida() const { return medio / 2; }                // one way, if both ways take the same
    double Cuadros() const { return Ida() * 60 / 1000; }    // of a game at 60 per second
};

inline Resultado Resume(const std::vector<Eco> &ecos)
{
    Resultado r;
    std::vector<double> ms;
    std::vector<int64_t> llegadas;
    double antes = -1, suma = 0;
    int cambios = 0;
    for (const auto &e : ecos)
    {
        if (!e.salio)
            continue;
        r.mandados++;
        if (e.volvio < e.salio)
        {
            r.perdidos++;
            continue;
        }
        const double t = (double)(e.volvio - e.salio) / 1000;
        if (antes >= 0)
            suma += std::fabs(t - antes), cambios++;
        antes = t;
        ms.push_back(t);
        llegadas.push_back(e.volvio);
    }
    if (ms.empty())
    {
        if (r.mandados >= 60)
            r.nota = Nota::Mala;
        return r;
    }
    std::sort(ms.begin(), ms.end());
    std::sort(llegadas.begin(), llegadas.end());
    // the smallest value that has at least that part of them at or under it
    const auto parte = [&](double p) { return ms[(size_t)std::max(0.0, std::ceil(p * (double)ms.size()) - 1)]; };
    r.minimo = ms.front(), r.medio = parte(.5), r.p95 = parte(.95), r.p99 = parte(.99), r.peor = ms.back();
    r.brinco = cambios ? suma / cambios : 0;
    for (size_t i = 1; i < llegadas.size(); i++)
        r.hueco = std::max(r.hueco, (double)(llegadas[i] - llegadas[i - 1]) / 1000);
    // A guide for a fighting game, not a promise: nobody has measured yet what the game itself stands.
    if (ms.size() < 60)
        r.nota = r.perdidos * 2 > r.mandados ? Nota::Mala : Nota::SinDatos;
    else if (r.p95 <= 40 && r.Perdida() < .5)
        r.nota = Nota::Buena;
    else if (r.p95 <= 90 && r.Perdida() < 2)
        r.nota = Nota::Regular;
    else
        r.nota = Nota::Mala;
    return r;
}
} // namespace Medida
