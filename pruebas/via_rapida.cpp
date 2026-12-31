// See via_rapida.py. The app's real receiving loop.
#include "UdpVideoSession.hpp"
#include <arpa/inet.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <memory>
#include <mutex>
#include <netinet/in.h>
#include <string>
#include <sys/select.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>
extern "C" int Sala(int, int, int);
struct Foto { uint32_t numero; bool entera; int64_t us; };
static std::vector<Foto> g_fotos;
static std::vector<std::string> g_dicho;
namespace NroAudio { static void Push(const uint8_t *, size_t) {} }
namespace Network::Punch
{
namespace
{
constexpr int SocketTunel = 0x7000;
struct Falso
{
    bool Bombea(int, const std::function<void(const uint8_t *, size_t)> &) { return false; }
    long Lee(uint8_t *, size_t) { return 0; }
    void MandaDatagrama(const uint8_t *, size_t) {}
    std::string Camino() { return ""; }
};
std::shared_ptr<Falso> g_tunel;
std::atomic<bool> g_requestKeyframe{false}, g_atHome{false}, g_fin{false};
std::mutex g_sendMutex;
bool Cancelled() { return g_fin; }
void Log(const std::string &l) { printf("  app: %s\n", l.c_str()); g_dicho.push_back(l); }
void SetTimeouts(int, int) {}
bool SendAll(int s, const void *p, size_t n) { return send(s, p, n, MSG_NOSIGNAL) == (ssize_t)n; }
void PushFrame(std::vector<uint8_t> d, bool)
{
    Foto f;
    memcpy(&f.numero, d.data() + 5, 4);
    f.entera = d[4] == 0x65;
    f.us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    g_fotos.push_back(f);
}
#include "StreamLoop.inc"
} // namespace
} // namespace Network::Punch
int main(int, char **v)
{
    const std::string caso = v[1];
    const int sorda = caso == "normal" ? 0 : caso == "tarde" ? 5000 : 60000, segundos = caso == "nunca" ? 10 : 8;
    int mal = 0;
    const auto es = [&](bool bien, const char *que) { if (!bien) printf("MAL %s: %s\n", caso.c_str(), que), mal++; };
    const int puerta = socket(AF_INET, SOCK_STREAM, 0), app = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t n = sizeof(a);
    bind(puerta, (sockaddr *)&a, n), listen(puerta, 1), getsockname(puerta, (sockaddr *)&a, &n);
    connect(app, (sockaddr *)&a, n);
    const int sala = accept(puerta, nullptr, nullptr);
    int fin = -9;
    std::thread h([&] { fin = Sala(sala, sorda, segundos); shutdown(sala, SHUT_RDWR); });
    uint8_t r[72];
    es(recv(app, r, sizeof(r), MSG_WAITALL) == 72, "respuesta");
    Network::Punch::StreamLoop(app, r, sockaddr_in{}, true);
    h.join();
    int huecos = 0;
    int64_t peor = 0;
    for (size_t i = 1; i < g_fotos.size(); i++)
    {
        huecos += g_fotos[i].numero != g_fotos[i - 1].numero + 1 && !g_fotos[i].entera;
        es(g_fotos[i].numero > g_fotos[i - 1].numero, "en orden");
        peor = std::max(peor, g_fotos[i].us - g_fotos[i - 1].us);
    }
    bool cambio = false, sigue = false;
    for (const auto &l : g_dicho)
        cambio |= l.find("changed over") != l.npos, sigue |= l.find("stays on TCP") != l.npos;
    printf("%s: %zu imagenes, %d sin su anterior, peor pausa %.0f ms, termina por %s\n", caso.c_str(), g_fotos.size(), huecos, peor / 1000.0, fin == 1 ? "UDP" : fin == 0 ? "TCP" : "error");
    es(!huecos && !g_fotos.empty() && g_fotos[0].entera, "nunca una imagen sin la anterior");
    es(g_fotos.size() > (size_t)segundos * 60 * 9 / 10 && peor < 250000, "sin pausas al cambiar");
    es(fin == (caso == "nunca" ? 0 : 1), "por donde termina");
    es(cambio == (caso == "tarde") && sigue == (caso == "nunca"), "lo que dice el registro");
    return mal;
}
