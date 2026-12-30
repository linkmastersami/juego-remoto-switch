// Dos pantallas a la vez: ninguna debe quedarse congelada porque la otra vaya un poco adelante.
// Imita al codificador y a los que miran, milisegundo a milisegundo, con las reglas de FilaVideo.h y con las de antes.
#include "../Source/Host/source/modes/FilaVideo.h"
#include <algorithm>
#include <cstdio>
#include <deque>
#include <random>
#include <vector>
static int fallas = 0;
static void es(bool bien, const char *caso)
{
    std::printf("  %s: %s\n", bien ? "bien" : "FALLA", caso);
    fallas += !bien;
}
struct Cuadro { uint64_t turno; bool entera; };
struct Quien
{
    double porCuadro, porEntera; // ms que tarda en mandar cada uno
    double tropiezo;             // qué tan seguido un cuadro se tarda de 20 a 45 ms más
    int muereEn = -1;            // desde este ms ya no manda nada
    std::deque<Cuadro> fila;
    uint64_t ultimo = 0, mandando = 0, hecho = 0, esperado = 0;
    bool espera = true;
    double falta = 0;
    int vistos = 0, tarde = 0, laguna = 0, peor = 0;
};
static void corre(std::vector<Quien> &q, bool nueva, int dura)
{
    std::mt19937 azar(7);
    std::uniform_real_distribution<double> d(0, 1);
    uint64_t turno = 0;
    int siguiente = 0, desdeEntera = 0, entrego = 0, pidio = -100000;
    bool pide = true;
    for (int ms = 0; ms < dura; ms++)
    {
        for (auto &v : q)
        {
            v.laguna++;
            if (ms > 1000) v.peor = std::max(v.peor, v.laguna);
            if (v.muereEn >= 0 && ms >= v.muereEn) continue;
            if (v.mandando && (v.falta -= 1) <= 0)
            {
                v.hecho = v.mandando, v.mandando = 0, v.laguna = 0;
                if (ms > 1000) v.vistos++;
            }
            if (!v.mandando && !v.fila.empty())
            {
                const Cuadro c = v.fila.front();
                v.fila.pop_front();
                if (nueva && FilaTurno(v.ultimo, (uint32_t)v.fila.size()) != c.turno) es(false, "el número del cuadro que sale");
                if (!c.entera && c.turno != v.esperado) es(false, "se saltó un cuadro del que depende el siguiente");
                v.esperado = c.turno + 1;
                v.mandando = c.turno;
                v.falta = (c.entera ? v.porEntera : v.porCuadro) + (d(azar) < v.tropiezo ? 20 + 25 * d(azar) : 0);
            }
        }
        // Viewers_VideoWaitDelivery
        bool alguien = !turno, atraso = false, pendiente = false;
        for (auto &v : q)
        {
            alguien |= v.hecho >= turno;
            pendiente |= v.mandando == turno || (!v.fila.empty() && v.ultimo == turno);
            atraso |= nueva && FilaAguanta((uint32_t)v.fila.size(), (uint64_t)(ms - entrego) * 1000000);
        }
        if (ms < siguiente || (pendiente && (!alguien || atraso))) continue;
        // Viewers_VideoSubmit
        const bool entera = pide || desdeEntera >= 240;
        desdeEntera = entera ? 1 : desdeEntera + 1;
        pide = false, turno++, entrego = ms, siguiente = ms + 16;
        bool otra = false;
        for (auto &v : q)
        {
            FilaQue que;
            if (nueva) que = FilaDecide((uint32_t)v.fila.size(), true, v.espera, entera);
            else que = v.espera || !v.fila.empty() ? (entera ? Fila_VaciaMete : v.espera ? Fila_Tira : Fila_Vacia) : Fila_Mete;
            if (que != Fila_Mete) v.tarde += !v.espera, v.fila.clear();
            if (que == Fila_Vacia) v.espera = otra = true;
            if (que == Fila_Vacia || que == Fila_Tira) continue;
            v.fila.push_back({turno, entera});
            v.ultimo = turno, v.espera = false;
        }
        if (otra && ms - pidio >= 1000) pidio = ms, pide = true;
    }
}
static std::vector<Quien> prueba(const char *caso, const std::vector<Quien> &quienes, bool nueva)
{
    auto q = quienes;
    corre(q, nueva, 61000);
    std::printf("%s, %s\n", caso, nueva ? "ahora" : "antes");
    for (auto &v : q) std::printf("  %4.1f cuadros por segundo, lo más congelada %d ms, se atrasó %d veces\n", v.vistos / 60.0, v.peor, v.tarde);
    return q;
}
int main()
{
    const Quien igual{3, 22, 0.03}, algoLento{6, 40, 0.05};
    auto a = prueba("Dos pantallas parecidas", {igual, igual}, false);
    es(a[0].peor > 500 && a[1].peor > 500, "la falla de antes sale aquí");
    a = prueba("Dos pantallas parecidas", {igual, igual}, true);
    es(a[0].peor < 200 && a[1].peor < 200 && a[0].vistos > 50 * 60 && a[1].vistos > 50 * 60, "las dos fluidas");
    a = prueba("Una más lenta", {igual, algoLento}, true);
    es(a[0].peor < 200 && a[1].peor < 200 && a[1].vistos > 45 * 60, "las dos fluidas");
    a = prueba("Tres pantallas", {igual, algoLento, igual}, true);
    es(a[0].peor < 250 && a[1].peor < 250 && a[2].peor < 250, "las tres fluidas");
    a = prueba("Una no alcanza ni 25 por segundo", {igual, {40, 80, 0}}, true);
    es(a[0].vistos > 28 * 60 && a[0].peor < 200, "la buena sigue bien");
    Quien muere = igual;
    muere.muereEn = 5000;
    a = prueba("Una pierde el internet", {igual, muere}, true);
    es(a[0].vistos > 50 * 60 && a[0].peor < 200, "la otra ni lo nota");
    a = prueba("Una sola", {igual}, true);
    es(a[0].vistos > 50 * 60 && a[0].tarde == 0, "igual que siempre");
    es(FilaDecide(FILA_MAX, true, false, false) == Fila_Vacia && FilaDecide(1, false, false, false) == Fila_Vacia, "llena: vacía y pide una entera");
    es(FilaDecide(FILA_MAX, true, false, true) == Fila_VaciaMete, "llena y llega una entera: empieza con ella");
    std::puts(fallas ? "fila: MAL" : "fila: todo bien");
    return fallas;
}
