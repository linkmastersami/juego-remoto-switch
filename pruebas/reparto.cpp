// The quality every viewer gets, and how fast it comes back after a bad moment.
#include "../Source/Host/source/modes/Reparto.h"
#include "../Source/Host/source/net/delivery_control.h"
#include <cstdio>
#include <initializer_list>
static int mal = 0;
static void Es(bool bien, const char *que)
{
    if (!bien)
        printf("MAL: %s\n", que), mal++;
}
static uint32_t Meta(std::initializer_list<RepartoPantalla> l, uint32_t techo)
{
    return RepartoMeta(l.begin(), (uint32_t)l.size(), techo);
}
int main()
{
    const uint32_t T = 4500000;
    Es(Meta({}, T) == T, "nadie");
    Es(Meta({{128000, false}}, 7464000) == 128000, "sola: la suya, aunque sea poca");
    Es(Meta({{128000, false}, {T, true}}, T) == 4000000, "la Switch atorada ya no hunde al telefono");
    Es(Meta({{T, false}, {2000000, true}}, T) == 2000000, "el telefono con poco internet recibe lo que aguanta");
    Es(Meta({{128000, false}, {2000000, true}}, T) == 2000000, "la Switch no baja al telefono de lo suyo");
    Es(Meta({{128000, false}, {1000000, false}}, T) == 1000000, "dos lentas: la mejor de ellas");
    Es(Meta({{4200000, false}, {T, true}}, T) == 4200000, "arriba del piso manda la menor");
    Es(Meta({{128000, false}, {3000000, true}, {3000000, false}}, 3000000) == 3000000, "tres pantallas, techo bajo");
    // Real control: a stall takes it to the bottom, then clean reports every 250 ms.
    NqControl c;
    NqReset(&c);
    uint64_t t = 1000000;
    uint32_t n = 0;
    const auto informe = [&](uint32_t edad, uint32_t hueco) {
        t += 250000;
        const NqReport r = {++n, hueco, t - edad};
        NqApply(&c, &r, t, 7464000);
    };
    informe(5000, 0);
    for (int i = 0; i < 200 && c.target_bps > NQ_MIN_VIDEO_BPS; i++)
        informe(5000, 900000);
    Es(c.target_bps == NQ_MIN_VIDEO_BPS, "toca fondo");
    int buena = 0, toda = 0;
    for (int i = 1; i <= 2400 && !toda; i++)
    {
        informe(5000, 17000);
        if (!buena && c.target_bps >= 2000000)
            buena = i;
        if (c.target_bps >= 7464000)
            toda = i;
    }
    printf("de 128 kbps a 2 Mbps en %.0f s, a toda la calidad en %.0f s\n", buena / 4.0, toda / 4.0);
    Es(buena && buena / 4 <= 40 && toda && toda / 4 <= 120, "se recupera pronto");
    printf("reparto: %s\n", mal ? "MAL" : "todo bien");
    return mal != 0;
}
