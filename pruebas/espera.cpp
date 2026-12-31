// How long a picture waits in the app before it is shown.
#include "../Source/Nro/source/Network/Playout.hpp"
#include <cstdio>
#include <cstdlib>
using namespace Network::Punch;
static int mal = 0;
static void Es(bool bien, const char *que)
{
    if (!bien)
        printf("MAL: %s\n", que), mal++;
}
struct R { double espera, tarde; bool orden; };
// 60 pictures per second; most take 2-8 ms, one in `cada` takes `extra` more.
static R Corre(bool casa, int cada, int extra)
{
    PresentationSchedule s;
    s.AtHome(casa);
    srand(3);
    double suma = 0;
    int n = 0, tarde = 0;
    int64_t antes = 0;
    bool orden = true;
    for (int i = 0; i < 60 * 120; i++)
    {
        const int64_t sale = 1000000 + i * 16667LL, llega = sale + 2000 + rand() % 6000 + (i % cada == cada - 1 ? extra : 0);
        const int64_t p = s.PresentAt(sale, llega);
        orden &= p >= llega && p >= antes && p <= std::max(llega + PresentationSchedule::MaxExtraUs, antes);
        antes = p;
        if (i > 300)
            suma += (double)(p - sale - 2000) / 1000, n++, tarde += p == llega && i % cada != cada - 1 ? 1 : 0;
    }
    return {suma / n, 100.0 * tarde / n, orden};
}
int main()
{
    const R a = Corre(false, 45, 45000), b = Corre(true, 45, 45000), c = Corre(true, 1000000, 0);
    printf("espera por imagen con un tropiezo por segundo: antes %.0f ms, en casa %.0f ms; red limpia %.0f ms\n", a.espera, b.espera, c.espera);
    Es(a.orden && b.orden && c.orden, "nunca antes de llegar ni en desorden");
    Es(b.espera < 32 && b.espera < a.espera * .6, "en casa espera mucho menos");
    Es(c.espera < 20 && b.tarde < 5, "sin cortar las que llegan bien");
    PresentationSchedule s;
    PresentationSchedule t;
    t.AtHome(false);
    bool igual = true;
    for (int i = 0; i < 3000; i++)
    {
        const int64_t x = 1000000 + i * 16667LL, y = x + rand() % 30000;
        igual &= s.PresentAt(x, y) == t.PresentAt(x, y);
    }
    Es(igual, "por internet, igual que siempre");
    // One is shown per refresh and one arrives: what a burst left waiting stays until it is noticed.
    Backlog f;
    size_t cola = 0;
    int tiradas = 0;
    for (int i = 0; i < 1200; i++)
    {
        cola += i == 100 ? 4 : 1;
        size_t deja = 3;
        if (f.TooMany(cola))
            deja = cola - 1;
        for (; cola > std::min<size_t>(deja, 3); cola--)
            tiradas += i > 100;
        cola--;
    }
    Es(cola == 0 && tiradas == 2, "la fila se vacia, tirando una por segundo");
    Backlog g;
    bool toca = false;
    for (int i = 0; i < 6000; i++)
        toca |= g.TooMany(i % 50 == 0 ? 1 : 3);
    Es(!toca, "si a ratos se vacia, no tira nada");
    printf("espera: %s\n", mal ? "MAL" : "todo bien");
    return mal != 0;
}
