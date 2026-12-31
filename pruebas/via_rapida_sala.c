// The room's console: StreamRun's order of calls around the real UdpmVideo.c.
#include "modes/UdpmVideo.h"
static u64 g_sordaHasta;
static bool g_pide;
static u64 Us(void) { return armGetSystemTick() / 1000; }
int SocketUdp(void) { return socket(AF_INET, SOCK_DGRAM, 0); }
ssize_t Oye(int s, void *b, size_t n, int f, struct sockaddr *a, socklen_t *l)
{
    const ssize_t r = recvfrom(s, b, n, f, a, l);
    if (r >= 0 && Us() < g_sordaHasta)
    {
        errno = EAGAIN;
        return -1;
    }
    return r;
}
void NxrpVideo_RequestKeyframe(void) { g_pide = true; }
// A picture: header of 18 bytes, a slice (complete or not) and its number.
static u32 Imagen(u8 *w, u32 numero, bool entera)
{
    const u32 n = entera ? 40000 : 5000;
    const u32 magia = 0xCCCCCCCC;
    const u64 hora = Us();
    memset(w, 0x55, 18 + n);
    memcpy(w, &magia, 4), memcpy(w + 4, &n, 4), memcpy(w + 8, &hora, 8);
    w[16] = 1 | 4 | 16, w[17] = 0xFF;
    const u8 nal[] = {0, 0, 0, 1, entera ? 0x65 : 0x41};
    memcpy(w + 18, nal, 5), memcpy(w + 23, &numero, 4);
    return 18 + n;
}
static bool Todo(int s, const void *p, size_t n)
{
    for (size_t van = 0; van < n;)
    {
        const ssize_t r = send(s, (const u8 *)p + van, n - van, MSG_NOSIGNAL);
        if (r <= 0)
            return false;
        van += (size_t)r;
    }
    return true;
}
// Returns 1 if it ended over UDP. `sorda`: how long no datagram gets in.
int Sala(int s, int sorda, int segundos)
{
    static u8 w[50000];
    u8 r[72] = {0};
    const u32 seis = 6, ack = 0x3346514e;
    g_sordaHasta = Us() + (u64)sorda * 1000;
    const u64 oferta = UdpmVideo_Offer();
    memcpy(r, &seis, 4), memcpy(r + 4, &ack, 4), memcpy(r + 8, &oferta, 8);
    if (!oferta || !Todo(s, r, sizeof(r)))
        return -1;
    bool udp = UdpmVideo_Bind(s, 2000, "", 0), busca = !udp;
    const u64 desde = Us();
    bool pide = true;
    u32 numero = 0;
    for (u64 toca = desde; Us() - desde < (u64)segundos * 1000000;)
    {
        if (busca)
        {
            const int hay = UdpmVideo_Retry();
            if (hay > 0)
                udp = pide = true;
            else if (hay < 0)
                UdpmVideo_End();
            busca = hay == 0;
        }
        if (udp)
        {
            UdpmVideo_Service();
            if (!UdpmVideo_Alive())
                return -2;
        }
        u8 tira[256];
        while (recv(s, tira, sizeof(tira), MSG_DONTWAIT) > 0)
            ;
        if (Us() < toca)
        {
            usleep(1000);
            continue;
        }
        toca += 16667;
        pide |= g_pide, g_pide = false;
        const u32 n = Imagen(w, ++numero, pide);
        pide = false;
        u64 espera;
        if (udp ? !UdpmVideo_Send(w, n, &espera) : !Todo(s, w, n))
            return -3;
    }
    if (udp || busca)
        UdpmVideo_End();
    // the place is free again
    const u64 otra = UdpmVideo_Offer();
    UdpmVideo_End();
    return !otra ? -4 : udp;
}
