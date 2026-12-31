// The room's side: the real letters and tunnel of Directo.c over a pretended system.
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <math.h>
#include <netinet/in.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include "HostProtocol/MedidaWire.h"
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int32_t s32;
typedef pthread_mutex_t Mutex;
typedef struct { int nada; } Viewer;
typedef struct { u8 ptV, ptA, tiempo, huella[32]; } OfertaWeb;
typedef struct { u8 k; } CifraLlave;
#define VIEWER_MAX 3
#define DIRECTO_BASE 0x4000
#define SOCKET_INVALID -1
#define npf_snprintf snprintf
#define NetworkSupportLine(...) (printf("  sala: " __VA_ARGS__), puts(""))
#define bsdSendTo sendto
#define bsdRecvFrom recvfrom
#define bsdPoll poll
#define mutexTryLock(m) (!pthread_mutex_trylock(m))
#define mutexUnlock pthread_mutex_unlock
static u64 svcGetSystemTick(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (u64)t.tv_sec * 1000000000ull + (u64)t.tv_nsec; }
#define armTicksToNs(x) (x)
static void svcSleepThread(u64 ns) { usleep((useconds_t)(ns / 1000)); }
static void randomGet(void *p, size_t n) { for (size_t i = 0; i < n; i++) ((u8 *)p)[i] = (u8)rand(); }
static atomic_bool g_sirve = true, g_echado;
static bool Viewers_Kicked(Viewer *v) { (void)v; return atomic_load(&g_echado); }
// Hides nothing, but the seal notices any change, like the real one.
static void Sello(const u8 *nonce, const u8 *p, size_t n, u8 s[16])
{
    u64 a = 1469598103934665603ull;
    for (int i = 0; i < 12; i++) a = (a ^ nonce[i]) * 1099511628211ull;
    for (size_t i = 0; i < n; i++) a = (a ^ p[i]) * 1099511628211ull;
    memcpy(s, &a, 8); memcpy(s + 8, &a, 8);
}
static void Cifra_Sella(const CifraLlave *l, const u8 nonce[12], const void *e, size_t ne, const u8 *d, size_t n, u8 *sale, u8 sello[16])
{
    (void)l; (void)e; (void)ne;
    memmove(sale, d, n);
    Sello(nonce, sale, n, sello);
}
static bool Cifra_Abre(const CifraLlave *l, const u8 nonce[12], const void *e, size_t ne, const u8 *d, size_t n, u8 *sale, const u8 sello[16])
{
    u8 s[16];
    (void)l; (void)e; (void)ne;
    Sello(nonce, d, n, s);
    memmove(sale, d, n);
    return !memcmp(s, sello, 16);
}
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static int mbedtls_base64_encode(u8 *a, size_t max, size_t *largo, const u8 *p, size_t n)
{
    size_t k = 0;
    for (size_t i = 0; i < n; i += 3)
    {
        const u32 v = (u32)p[i] << 16 | (i + 1 < n ? (u32)p[i + 1] << 8 : 0) | (i + 2 < n ? p[i + 2] : 0);
        if (k + 5 > max) return -1;
        a[k++] = B64[v >> 18], a[k++] = B64[v >> 12 & 63], a[k++] = i + 1 < n ? B64[v >> 6 & 63] : '=', a[k++] = i + 2 < n ? B64[v & 63] : '=';
    }
    a[k] = 0, *largo = k;
    return 0;
}
static int mbedtls_base64_decode(u8 *a, size_t max, size_t *largo, const u8 *p, size_t n)
{
    size_t k = 0;
    u32 v = 0, bits = 0;
    for (size_t i = 0; i < n && p[i] != '='; i++)
    {
        const char *c = strchr(B64, p[i]);
        if (!c || !p[i]) return -1;
        v = v << 6 | (u32)(c - B64), bits += 6;
        if (bits >= 8) { bits -= 8; if (k >= max) return -1; a[k++] = (u8)(v >> bits); }
    }
    *largo = k;
    return 0;
}
static int SocketClose(int *s) { int r = close(*s); *s = -1; return r; }

//REAL//

static Tunel *g_t;
// An open tunnel on `s` whose guest is at `puerto`.
void Sala_Abre(int s, int puerto, int mide)
{
    Tunel *t = calloc(1, sizeof(*t));
    pthread_mutex_init(&t->m, NULL);
    t->ventana = 32, t->umbral = VENTANA_MANDA, t->srtt = 100, t->varia = 50, t->minimo = 1000, t->suVentana = VENTANA_MANDA;
    t->s = s, t->abierto = true, t->mide = mide, t->oido = AhoraUs();
    const struct sockaddr_in a = Dir(htonl(INADDR_LOOPBACK), htons((u16)puerto));
    atomic_store(&t->camino, Junta(&a));
    g_t = t;
}
unsigned Sala_Mide(void)
{
    Viewer v;
    Mide(g_t, &v);
    return g_t->ecos;
}
void Sala_Bombea(int ms)
{
    for (const u64 hasta = AhoraUs() + (u64)ms * 1000; AhoraUs() < hasta; usleep(500))
        Bombea(g_t);
}
unsigned Sala_Ecos(void) { return g_t->ecos; }
void Sala_Echa(void) { atomic_store(&g_echado, true); }
void Sala_Libera(void) { free(g_t); }
// The letters: 0 = as they should be.
int Sala_Cartas(void)
{
    static Codigo cod;
    static u8 sellada[768], claro[768];
    u8 publica[65];
    const Entrada mias[2] = {{inet_addr("192.168.100.200"), 65535, Via_Casa}, {inet_addr("200.200.200.200"), 65535, Via_Publica}};
    static Carta c;
    for (int mide = 0; mide < 2; mide++)
    {
        randomGet(publica, 65);
        const u32 n = EscribeCarta(&cod, "aqui", "0123456789abcdef01234567", "89abcdef0123456701234567", 4000000000u, true, publica, mide ? ",\"mide\":true" : "", mias, 2, sellada, sizeof(sellada));
        if (!n || !Cifra_Abre(&cod.llave, sellada, cod.buzon, 32, sellada + 28, n - 28, claro, sellada + 12))
            return 1;
        if (!LeeCarta((const char *)claro, n - 28, &c) || c.mide != (bool)mide || !c.cambia || c.entradas != 2 || memcmp(c.publica, publica, 65))
            return 2;
        // An older module meets the word for the first time: whatever it does not know is skipped the same way.
        char *k = strstr((char *)claro, "\"mide\"");
        if (mide && (!k || (memcpy(k, "\"nuev\"", 6), !LeeCarta((const char *)claro, n - 28, &c)) || c.mide || c.entradas != 2))
            return 3;
    }
    return 0;
}
