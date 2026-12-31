// The numbers shown after measuring the way between two consoles.
#include "../Source/Nro/source/Network/Medida.hpp"
#include <cstdio>
using namespace Medida;
static int mal = 0;
static void Es(bool bien, const char *que)
{
    if (!bien)
        printf("MAL: %s\n", que), mal++;
}
static bool Casi(double a, double b)
{
    return std::fabs(a - b) < 1e-6;
}
static std::vector<Eco> Serie(int n, double ms)
{
    std::vector<Eco> v;
    for (int i = 0; i < n; i++)
        v.push_back({1000000 + i * 16666LL, 1000000 + i * 16666LL + (int64_t)(ms * 1000)});
    return v;
}
int main()
{
    Es(Resume({}).nota == Nota::SinDatos, "vacio");
    auto v = Serie(1800, 20);
    auto r = Resume(v);
    Es(r.mandados == 1800 && !r.perdidos && Casi(r.medio, 20) && Casi(r.p99, 20) && Casi(r.brinco, 0) && Casi(r.hueco, 16.666), "parejo");
    Es(Casi(r.Ida(), 10) && Casi(r.Cuadros(), .6) && r.nota == Nota::Buena, "ida y cuadros");
    // 1..100 ms: the percentiles are exact
    std::vector<Eco> w;
    for (int i = 1; i <= 100; i++)
        w.push_back({i * 1000000LL, i * 1000000LL + i * 1000LL});
    r = Resume(w);
    Es(Casi(r.minimo, 1) && Casi(r.medio, 50) && Casi(r.p95, 95) && Casi(r.p99, 99) && Casi(r.peor, 100) && Casi(r.brinco, 1), "percentiles");
    Es(r.nota == Nota::Mala, "p95 alto");
    // one in ten lost
    for (size_t i = 0; i < v.size(); i += 10)
        v[i].volvio = 0;
    r = Resume(v);
    Es(r.perdidos == 180 && Casi(r.Perdida(), 10) && r.nota == Nota::Mala && Casi(r.hueco, 33.332), "perdidos");
    Es(Resume(Serie(1800, 70)).nota == Nota::Regular, "regular");
    // a one second stall in mid-session
    v = Serie(1800, 20);
    for (size_t i = 900; i < v.size(); i++)
        v[i].salio += 1000000, v[i].volvio += 1000000;
    Es(Resume(v).hueco > 1000, "hueco");
    // out of order arrivals do not make a negative gap
    v = Serie(100, 20);
    v[50].volvio += 50000;
    r = Resume(v);
    Es(r.hueco >= 0 && Casi(r.peor, 70), "desorden");
    // not sent yet = not counted; everything lost = bad
    v = Serie(100, 20);
    v.resize(200);
    Es(Resume(v).mandados == 100, "sin mandar");
    for (auto &e : v)
        e.volvio = 0;
    Es(Resume(v).nota == Nota::Mala, "todo perdido");
    Es(Resume(Serie(10, 20)).nota == Nota::SinDatos, "muy pocos");
    printf("medida: %s\n", mal ? "MAL" : "todo bien");
    return mal != 0;
}
