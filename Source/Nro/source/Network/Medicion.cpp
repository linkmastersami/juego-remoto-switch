// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games. Free software under the GNU GPL version 2 (see LICENSE).
#include "Medicion.hpp"
#include "../HostProtocol/MedidaWire.h"
#include "Directo.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <mutex>
#include <system_error>
#include <thread>
#include <switch.h>

namespace Network::Medicion
{
namespace
{
std::mutex g_m; // guards g_estado
Estado g_estado;
std::atomic<bool> g_cancela{false};
std::thread g_hilo;

int64_t AhoraUs()
{
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
// One file with every measurement. No code nor address is written.
void Anota(const std::string &linea)
{
    if (FILE *f = fopen("/config/nxremoteplay/medicion.txt", "a"))
    {
        const time_t t = time(nullptr);
        tm lt{};
        localtime_r(&t, &lt);
        fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d %s\n", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec, linea.c_str());
        fclose(f);
    }
}
void Pon(Paso p)
{
    std::lock_guard<std::mutex> l(g_m);
    g_estado.paso = p;
}
void Fallo(Falla f, const char *texto)
{
    Anota(std::string("no se pudo medir: ") + texto);
    std::lock_guard<std::mutex> l(g_m);
    g_estado.paso = Paso::Error;
    g_estado.falla = f;
}

void Mide(Directo::Tunel &tunel)
{
    constexpr int Total = MEDIDA_POR_SEGUNDO * MEDIDA_SEGUNDOS;
    constexpr int64_t Cada = 1000000 / MEDIDA_POR_SEGUNDO, Espera = 1500000;
    std::vector<::Medida::Eco> ecos(Total);
    // Runs in this same thread, from Bombea.
    tunel.alVolver = [&ecos](const uint8_t *p, size_t n) {
        uint32_t i;
        if (n != MEDIDA_BYTES)
            return;
        memcpy(&i, p, 4);
        if (i < ecos.size() && ecos[i].salio && !ecos[i].volvio)
            ecos[i].volvio = AhoraUs();
    };
    // Drawing the screen must not hold back a packet that already arrived.
    svcSetThreadPriority(CUR_THREAD_HANDLE, 0x2B);
    uint8_t b[MEDIDA_BYTES] = {};
    const int64_t desde = AhoraUs();
    int64_t vista = 0;
    uint32_t van = 0;
    bool vivo = true;
    while (vivo && !g_cancela)
    {
        const int64_t t = AhoraUs();
        if (van < (uint32_t)Total && t >= desde + (int64_t)van * Cada)
        {
            memcpy(b, &van, 4);
            ecos[van].salio = AhoraUs();
            tunel.MandaEco(b, sizeof(b));
            van++;
            continue;
        }
        if (van == (uint32_t)Total && t > ecos[Total - 1].salio + Espera)
            break;
        if (t - vista > 500000)
        {
            vista = t;
            // The last ones are still on their way: they do not count as lost yet.
            std::vector<::Medida::Eco> hasta;
            for (const auto &e : ecos)
                if (e.salio && (e.volvio || t - e.salio > Espera))
                    hasta.push_back(e);
            const auto r = ::Medida::Resume(hasta);
            std::lock_guard<std::mutex> l(g_m);
            g_estado.r = r;
            g_estado.avance = (float)van / Total;
        }
        const int64_t falta = van < (uint32_t)Total ? desde + (int64_t)van * Cada - t : 20000;
        vivo = tunel.Bombea((int)std::max<int64_t>(1, std::min<int64_t>(20, falta / 1000)), nullptr);
    }
    tunel.alVolver = nullptr;
    if (g_cancela)
        return;
    const auto r = ::Medida::Resume(ecos);
    if (r.mandados - r.perdidos < MEDIDA_POR_SEGUNDO)
        return Fallo(Falla::Corte, "el enlace se corto antes de tiempo");
    char a[300];
    snprintf(a, sizeof(a),
             "%s: ida y vuelta %.1f ms (min %.1f, p95 %.1f, p99 %.1f, peor %.1f), brinco %.1f, hueco %.0f, perdidos %d de %d (%.2f%%), %s",
             tunel.Camino().c_str(), r.medio, r.minimo, r.p95, r.p99, r.peor, r.brinco, r.hueco, r.perdidos, r.mandados, r.Perdida(),
             vivo ? "completa" : "se corto al final");
    Anota(a);
    std::lock_guard<std::mutex> l(g_m);
    g_estado.r = r;
    g_estado.avance = 1;
    g_estado.paso = Paso::Lista;
}

void Corre(std::string id, std::string password)
{
    Directo::Invitado invitado(id, password, [](const std::string &linea) { Anota(linea); }, true);
    const auto respuesta = invitado.Espera(25000, g_cancela);
    if (g_cancela)
        return;
    if (respuesta == Directo::Invitado::Respuesta::Nada)
        return Fallo(Falla::Nadie, "nadie respondio");
    if (respuesta == Directo::Invitado::Respuesta::Lleno)
        return Fallo(Falla::Llena, "la sala esta llena");
    if (!invitado.SabeMedir())
        return Fallo(Falla::Vieja, "la otra consola tiene un modulo anterior");
    Pon(Paso::Enlazando);
    const auto tunel = invitado.Conecta(g_cancela);
    if (g_cancela)
        return;
    if (!tunel)
        return Fallo(Falla::Cerrado, "no hay camino directo entre las dos redes");
    {
        std::lock_guard<std::mutex> l(g_m);
        g_estado.enCasa = tunel->Camino() == "casa";
        g_estado.paso = Paso::Midiendo;
    }
    Mide(*tunel);
}
} // namespace

void Empieza(const std::string &id, const std::string &password)
{
    Para();
    Pon(Paso::Buscando);
    try
    {
        g_hilo = std::thread(Corre, id, password);
    }
    catch (const std::system_error &)
    {
        Fallo(Falla::Corte, "no hay hilo libre");
    }
}
void Para()
{
    g_cancela = true;
    if (g_hilo.joinable())
        g_hilo.join();
    g_cancela = false;
    std::lock_guard<std::mutex> l(g_m);
    g_estado = Estado{};
}
Estado Mira()
{
    std::lock_guard<std::mutex> l(g_m);
    return g_estado;
}
} // namespace Network::Medicion
