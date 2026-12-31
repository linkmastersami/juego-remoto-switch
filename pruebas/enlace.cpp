// See enlace.py.
#include "Medicion.hpp"
#include "Directo.hpp"
#include <arpa/inet.h>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <poll.h>
#include <sys/socket.h>
#include <thread>
#include <vector>
#include <unistd.h>
extern "C"
{
    void Sala_Abre(int, int, int);
    unsigned Sala_Mide();
    void Sala_Bombea(int);
    unsigned Sala_Ecos();
    void Sala_Echa();
    void Sala_Libera();
    int Sala_Cartas();
}
using namespace Network;
static int64_t Us() { return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static int Puerta(int &puerto)
{
    const int s = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t n = sizeof(a);
    bind(s, (sockaddr *)&a, n);
    getsockname(s, (sockaddr *)&a, &n);
    puerto = ntohs(a.sin_port);
    return s;
}
static void Sello(const uint8_t *nonce, const uint8_t *p, size_t n, uint8_t *s)
{
    uint64_t a = 1469598103934665603ull;
    for (int i = 0; i < 12; i++) a = (a ^ nonce[i]) * 1099511628211ull;
    for (size_t i = 0; i < n; i++) a = (a ^ p[i]) * 1099511628211ull;
    memcpy(s, &a, 8), memcpy(s + 8, &a, 8);
}
static bool g_sabe = true;
static std::shared_ptr<Directo::Tunel> g_tunel;
namespace Network::Directo
{
void Tunel::Manda(uint8_t tipo, const uint8_t *p, size_t n)
{
    uint8_t b[1600], nonce[12] = {};
    const uint64_t c = ++cuenta;
    memcpy(b, &c, 8), memcpy(nonce + 4, b, 8);
    b[8] = tipo;
    if (n) memcpy(b + 9, p, n);
    Sello(nonce, b + 8, n + 1, b + 9 + n);
    sockaddr_in a{};
    a.sin_family = AF_INET, a.sin_addr.s_addr = htonl(INADDR_LOOPBACK), a.sin_port = htons((uint16_t)puerto);
    sendto(s, b, n + 25, 0, (sockaddr *)&a, sizeof(a));
}
void Tunel::MandaEco(const uint8_t *p, size_t n) { Manda(9, p, n); }
bool Tunel::Bombea(int ms, const Datagrama &)
{
    pollfd f{s, POLLIN, 0};
    if (poll(&f, 1, ms) > 0)
    {
        uint8_t b[2048];
        ssize_t n;
        while ((n = recv(s, b, sizeof(b), MSG_DONTWAIT)) >= 25)
        {
            if (b[8] == 10) { vueltas++; if (alVolver) alVolver(b + 9, (size_t)n - 25); }
            if (b[8] == 7) cerrado = true;
        }
    }
    if (Us() - latido > 1000000) latido = Us(), Manda(8, nullptr, 0);
    return !cerrado;
}
Tunel::~Tunel()
{
    for (int i = 0; i < 3 && !cerrado; i++) Manda(7, nullptr, 0), usleep(15000);
}
std::shared_ptr<Tunel> Invitado::Conecta(const std::atomic<bool> &) { return std::move(g_tunel); }
bool Invitado::SabeMedir() { return g_sabe && mide; }
} // namespace Network::Directo

// The internet between both: every packet takes `ms`, and one echo in `pierde` is lost on the way back.
struct Red
{
    int a, pa, b, pb; // the guest talks to a, the room to b
    int invitado, sala, ms, pierde, perdidos = 0;
    std::atomic<bool> fin{false};
    std::thread h1, h2;
    Red(int invitado, int sala, int ms, int pierde) : invitado(invitado), sala(sala), ms(ms), pierde(pierde)
    {
        a = Puerta(pa), b = Puerta(pb);
        h1 = std::thread([this] { Pasa(a, b, this->sala, false); });
        h2 = std::thread([this] { Pasa(b, a, this->invitado, true); });
    }
    void Pasa(int de, int por, int puerto, bool vuelta)
    {
        struct P { int64_t t; std::vector<uint8_t> d; };
        std::deque<P> cola;
        int ecos = 0;
        while (!fin)
        {
            pollfd f{de, POLLIN, 0};
            const timespec corto{0, 200000};
            ppoll(&f, 1, &corto, nullptr);
            uint8_t x[2048];
            ssize_t n;
            while ((n = recv(de, x, sizeof(x), MSG_DONTWAIT)) > 0)
            {
                if (vuelta && pierde && x[8] == 10 && ++ecos % pierde == 0) { perdidos++; continue; }
                cola.push_back({Us() + ms * 1000, std::vector<uint8_t>(x, x + n)});
            }
            sockaddr_in d{};
            d.sin_family = AF_INET, d.sin_addr.s_addr = htonl(INADDR_LOOPBACK), d.sin_port = htons((uint16_t)puerto);
            for (; !cola.empty() && cola.front().t <= Us(); cola.pop_front())
                sendto(por, cola.front().d.data(), cola.front().d.size(), 0, (sockaddr *)&d, sizeof(d));
        }
    }
    void Para() { fin = true, h1.join(), h2.join(); }
};
int main(int, char **v)
{
    const std::string caso = v[1];
    int mal = 0;
    const auto es = [&](bool bien, const char *que) { if (!bien) printf("MAL %s: %s\n", caso.c_str(), que), mal++; };
    if (caso == "carta")
    {
        const int r = Sala_Cartas();
        es(!r, "cartas");
        printf("carta: %d\n", r);
        return mal;
    }
    int pi, ps;
    const int si = Puerta(pi), ss = Puerta(ps);
    if (caso == "normal") // someone who comes to play gets no echoes, whatever it asks for
    {
        Sala_Abre(ss, pi, 0);
        Directo::Tunel t(si, ps);
        uint8_t b[200] = {};
        for (int i = 0; i < 20; i++) t.MandaEco(b, sizeof(b));
        std::thread h([] { Sala_Bombea(300); });
        for (int i = 0; i < 30; i++) t.Bombea(10, nullptr);
        h.join();
        es(!t.vueltas && !Sala_Ecos(), "devolvio ecos a quien no mide");
        t.cerrado = true;
        Sala_Libera();
        return mal;
    }
    Red red(pi, ps, caso == "pierde" ? 25 : 15, caso == "pierde" ? 20 : 0);
    Sala_Abre(ss, red.pb, 1);
    g_sabe = caso != "vieja";
    g_tunel = std::make_shared<Directo::Tunel>(si, red.pa);
    std::thread sala;
    unsigned ecos = 0;
    if (g_sabe) sala = std::thread([&] { ecos = Sala_Mide(); });
    Medicion::Empieza("AAAAA", "BBBBB");
    Medicion::Estado e;
    const int64_t desde = Us();
    bool midio = false;
    while (Us() - desde < 40000000)
    {
        e = Medicion::Mira();
        midio |= e.paso == Medicion::Paso::Midiendo && e.avance > .1f;
        if (caso == "corte" && Us() - desde > 500000) Sala_Echa();
        if (e.paso == Medicion::Paso::Lista || e.paso == Medicion::Paso::Error) break;
        usleep(10000);
    }
    const auto r = e.r;
    if (caso == "vieja")
        es(e.paso == Medicion::Paso::Error && e.falla == Medicion::Falla::Vieja, "no aviso que la otra es vieja"), g_tunel->cerrado = true;
    else if (caso == "corte")
        es(e.paso == Medicion::Paso::Error && e.falla == Medicion::Falla::Corte, "no aviso el corte");
    else
    {
        const double real = 2.0 * red.ms;
        es(e.paso == Medicion::Paso::Lista && midio, "no termino");
        es(r.mandados == 360, "no mando 6 s a 60 por segundo");
        es(r.minimo >= real - .1 && r.medio < real + 3, "retraso");
        es(r.perdidos == red.perdidos && (red.pierde ? r.perdidos == 18 : !r.perdidos), "perdidos");
    }
    printf("%s: %d mandados, %d perdidos, medio %.2f, p95 %.2f, peor %.2f ms\n", caso.c_str(), r.mandados, r.perdidos, r.medio, r.p95, r.peor);
    Medicion::Para();
    es(Medicion::Mira().paso == Medicion::Paso::Nada, "no olvido");
    if (sala.joinable()) sala.join(); // the room notices by itself that the guest left
    if (caso == "parejo") es(ecos == 360, "la sala no devolvio todos");
    red.Para();
    Sala_Libera();
    return mal;
}
