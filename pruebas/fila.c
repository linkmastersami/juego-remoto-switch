// Pantallas imitadas para las funciones reales de Viewers.c; lo arma fila.py. El reloj avanza un milisegundo cada vez que la consola espera.
#include <stdint.h>
#include <stdbool.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "FilaVideo.h"
typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int Mutex, CondVar;
#define VIEWER_MAX 3
#define RING0 0xC0000u
#define RINGN 0x60000u
#define STREAM_PACKET_HEADER 0xCCCCCCCC
enum { PacketMeta_Type_Video = 1, PacketMeta_Content_Data = 4, PacketMeta_Content_MultiNal = 16 };
typedef struct { u32 Magic, DataSize; u64 Timestamp; u8 MetaData, ReplaySlot, pad[2]; } PacketHeader;
//FILA//
typedef struct
{
    int slot;
    bool streaming, needIdr, dropUntilIdr;
    volatile bool kick;
    Mutex lock;
    CondVar cv;
    VQ q;
    u64 queuedTicket, sendingTicket, completedTicket, completedNs;
    u64 lateNs;
    u32 frames, late;
} Viewer;
static Viewer g_viewers[VIEWER_MAX];
static u8 g_ring[VIEWER_MAX][RING0], g_send[VIEWER_MAX][RING0];
static atomic_int g_streamingCount;
static volatile u64 g_lastFrameTick;
//ESTADO//
static u64 ahora = 1000000000ULL;
static bool pide;
static void Milisegundo(void);
static int ViewerIndex(const Viewer *v) { return (int)(v - g_viewers); }
static u8 *RingOf(int i) { return g_ring[i]; }
static void mutexLock(Mutex *m) {}
static void mutexUnlock(Mutex *m) {}
static void condvarWakeOne(CondVar *c) {}
static void condvarWaitTimeout(CondVar *c, Mutex *m, u64 ns) {}
static u64 svcGetSystemTick(void) { return ahora; }
static u64 armTicksToNs(u64 t) { return t; }
static void svcSleepThread(u64 ns) { Milisegundo(); }
static void NxrpVideo_RequestKeyframe(void) { pide = true; }
static bool Viewers_VideoActive(void) { return atomic_load(&g_streamingCount) != 0; }
static bool CaptureVideoHasIdr(const void *d, u32 n) { return ((const u8 *)d)[0] == 1; }
//FUNCIONES//
// ---- los que miran ----
typedef struct { double cuadro, entera, tropiezo; int muere, atora; } Modo; // ms por cuadro, por cuadro completo; qué tan seguido tarda de 20 a 45 ms más
typedef struct { Modo m; bool manda; double falta; u64 numero, ultimoNs; bool sigue; int vistos, peor, congelada, quejas; } Pantalla;
static Pantalla g_p[VIEWER_MAX];
static int g_n, g_ms, fallas;
static double Azar(void) { return rand() / (RAND_MAX + 1.0); }
static void es(bool bien, const char *caso) { printf("  %s: %s\n", bien ? "bien" : "FALLA", caso); fallas += !bien; }
static void Milisegundo(void)
{
    ahora += 1000000;
    g_ms++;
    for (int i = 0; i < g_n; i++)
    {
        Pantalla *p = &g_p[i];
        Viewer *v = &g_viewers[i];
        const int sin = (int)((ahora - p->ultimoNs) / 1000000);
        if (g_ms > 1000 && sin > p->peor) p->peor = sin;
        if (p->m.muere && g_ms > p->m.muere) continue;
        if (g_ms > 1000 && sin > 200) p->congelada++;
        if (sin && sin % 3000 == 0) pide = true, p->quejas++; // el navegador pide una completa a los tres segundos sin imagen
        if (p->m.atora && g_ms % 10000 == p->m.atora && p->manda) p->falta += 400; // se atora de golpe
        else if (p->m.atora && g_ms % 10000 == p->m.atora) p->m.atora++;
        if (p->manda && (p->falta -= 1) <= 0)
        {
            Viewers_WebVideoSent(v);
            p->manda = false, p->ultimoNs = ahora;
            p->vistos += g_ms > 1000;
        }
        const u8 *d;
        u32 n;
        if (p->manda || !Viewers_NextVideo(v, &d, &n, 0)) continue;
        PacketHeader h;
        u64 numero;
        memcpy(&h, d, sizeof(h));
        memcpy(&numero, d + sizeof(h) + 8, 8);
        const bool entera = d[sizeof(h)] == 1;
        if (h.DataSize + sizeof(h) != n || h.Timestamp != numero) es(false, "el cuadro llega entero");
        if (!entera && numero != p->numero + 1) es(false, "nunca falta el cuadro anterior");
        if (v->sendingTicket != numero) es(false, "el número del cuadro que sale");
        p->numero = numero, p->manda = true;
        p->falta = (entera ? p->m.entera : p->m.cuadro) + (Azar() < p->m.tropiezo ? 20 + 25 * Azar() : 0);
    }
}
static void Corre(const char *caso, const Modo *m, int n)
{
    static u8 dato[100000];
    memset(g_viewers, 0, sizeof(g_viewers));
    memset(g_p, 0, sizeof(g_p));
    g_n = n, g_ms = 0;
    g_videoTicket = 0, g_videoResyncNs = 0;
    atomic_store(&g_streamingCount, n);
    srand(7);
    for (int i = 0; i < n; i++)
    {
        g_viewers[i].slot = i, g_viewers[i].streaming = g_viewers[i].needIdr = true;
        g_viewers[i].q.size = i ? RINGN : RING0;
        g_p[i].m = m[i], g_p[i].ultimoNs = ahora;
    }
    pide = true;
    for (int desde = 0, toca = 0; g_ms < 61000;)
    {
        while (g_ms < toca) Milisegundo();
        toca = g_ms + 16;
        const bool entera = pide || desde >= 240;
        desde = entera ? 1 : desde + 1;
        pide = false;
        const u64 numero = g_videoTicket + 1;
        dato[0] = entera;
        memcpy(dato + 8, &numero, 8);
        Viewers_VideoSubmit(dato, entera ? 90000 : 6000, numero);
        Viewers_VideoWaitDelivery();
    }
    printf("%s\n", caso);
    for (int i = 0; i < n; i++)
        printf("  %4.1f cuadros por segundo, lo más congelada %4d ms, %4.1f%% del tiempo congelada, el navegador se quejó %d veces\n", g_p[i].vistos / 60.0, g_p[i].peor, g_p[i].congelada / 600.0, g_p[i].quejas);
}
int main(int argc, char **argv)
{
    const bool nueva = !strcmp(argv[1], "ahora");
    const Modo igual = {3, 22, 0.03}, lento = {6, 40, 0.05}, pesimo = {40, 80, 0}, corta = {3, 22, 0.03, 5000};
    printf("==== %s\n", argv[1]);
    Corre("Dos pantallas parecidas", (Modo[]){igual, igual}, 2);
    if (!nueva)
    {
        es(g_p[0].peor > 2000 && g_p[1].peor > 2000, "sale la falla que vio Samuel");
        return fallas;
    }
    es(g_p[0].peor < 200 && g_p[1].peor < 200 && g_p[0].vistos > 3000 && g_p[1].vistos > 3000, "las dos fluidas");
    Corre("Una más lenta", (Modo[]){igual, lento}, 2);
    es(g_p[0].peor < 200 && g_p[1].peor < 200 && g_p[1].vistos > 2700, "las dos fluidas");
    Corre("Tres pantallas", (Modo[]){igual, lento, igual}, 3);
    es(g_p[0].peor < 250 && g_p[1].peor < 250 && g_p[2].peor < 250, "las tres fluidas");
    Corre("Una no alcanza ni 25 por segundo", (Modo[]){igual, pesimo}, 2);
    es(g_p[0].vistos > 2700 && g_p[0].peor < 250, "la buena sigue bien");
    es(!g_p[1].quejas, "la mala no se queda esperando");
    Corre("Una pierde el internet", (Modo[]){igual, corta}, 2);
    es(g_p[0].vistos > 2900 && g_p[0].peor < 250, "la otra ni lo nota");
    Corre("Una sola", (Modo[]){igual}, 1);
    es(g_p[0].vistos > 2900 && g_p[0].peor < 200, "igual que siempre");
    Corre("Una sola, y lenta", (Modo[]){pesimo}, 1);
    es(g_p[0].vistos > 1300 && g_p[0].peor < 250 && !g_p[0].quejas, "va a su paso, sin congelarse");
    const Modo floja = {40, 80, 0.05};
    Corre("Dos lentas", (Modo[]){floja, floja}, 2);
    es(g_p[0].vistos > 1000 && g_p[1].vistos > 1000 && !g_p[0].quejas && !g_p[1].quejas, "las dos siguen");
    // Se atoran 0.4 s de verdad, casi juntas: pierden el hilo y tienen que recuperarlo pronto.
    Corre("Las dos se atoran casi juntas, cada 10 segundos", (Modo[]){{3, 22, 0, 0, 5000}, {3, 22, 0, 0, 5300}}, 2);
    es(g_viewers[0].late + g_viewers[1].late > 0, "sí perdieron el hilo");
    es(g_p[0].peor < 1200 && g_p[1].peor < 1200 && !g_p[0].quejas && !g_p[1].quejas, "se recuperan sin que el navegador se queje");
    return fallas;
}
