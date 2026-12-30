// El botón nunca debe visitar al módulo sin descansar, aunque lo toquen sin parar.
#include "../Source/Boton/source/ritmo.hpp"
#include <cstdio>
int main()
{
    std::atomic<bool> prisa{false}, corre{true};
    int fallas = 0;
    // Visitas en 10 segundos; toca(ms) dice si alguien toca el botón en ese momento.
    auto visitas = [&](auto toca) {
        int reloj = 0, cuenta = 0;
        prisa = false;
        while (reloj < 10000 && cuenta < 100000)
        {
            ++cuenta;
            Ritmo::Descansa(1000, prisa, corre, [&](int ms) { reloj += ms; if (toca(reloj)) prisa = true; });
        }
        return cuenta;
    };
    auto revisa = [&](const char *caso, int salio, int min, int max) {
        std::printf("%s: %d visitas en 10 s\n", caso, salio);
        if (salio < min || salio > max) std::printf("FALLA: se esperaban de %d a %d\n", min, max), ++fallas;
    };
    revisa("sin tocar", visitas([](int) { return false; }), 10, 10);
    revisa("un toque", visitas([](int t) { return t == 2500; }), 11, 12);
    revisa("tocando sin parar", visitas([](int) { return true; }), 10, 100);
    corre = false;
    revisa("cerrando", visitas([](int) { return false; }), 10, 100);
    std::puts(fallas ? "ritmo: MAL" : "ritmo: todo bien");
    return fallas;
}
