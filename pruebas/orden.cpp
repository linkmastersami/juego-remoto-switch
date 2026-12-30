// Qué hace cada toque del botón flotante con la sala.
#include "../Source/Boton/source/orden.hpp"
#include <cstdio>
using T = Orden::Toque;
static int fallas = 0;
static void es(bool bien, const char *caso)
{
    std::printf("%s: %s\n", bien ? "bien" : "FALLA", caso);
    fallas += !bien;
}
int main()
{
    Orden o;
    es(o.Tocar(0, false, false, 0) == T::Nada && o.porEnviar == -1, "sin respuesta del modulo no hace nada");
    es(o.Tocar(100, true, false, 0) == T::Abrir && o.porEnviar == 1, "cerrada: un toque abre");
    es(o.Tocar(200, true, false, 0) == T::Nada, "otro toque mientras abre no la cierra");
    o.Enviada(300, false, false);
    es(o.porEnviar == 1, "la app ocupaba el modulo: se vuelve a intentar");
    o.Estado(300, true, true);
    es(o.meta == 1, "no la da por abierta antes de enviar la orden");
    o.Enviada(500, true, true), o.Estado(500, true, true);
    es(o.meta == -1 && o.porEnviar == -1, "queda abierta");
    es(o.Tocar(1000, true, true, 0) == T::Cerrar && o.porEnviar == 0, "abierta y vacia: un toque cierra");
    o.Enviada(1100, true, true), o.Estado(1100, true, false);
    es(o.meta == -1, "queda cerrada");
    es(o.Tocar(2000, true, true, 1) == T::Confirmar && o.porEnviar == -1, "con alguien jugando pide confirmar");
    es(o.Tocar(7000, true, true, 1) == T::Confirmar, "la confirmacion caduca");
    es(o.Tocar(8000, true, true, 1) == T::Cerrar && o.porEnviar == 0, "el segundo toque cierra");
    o.Estado(18000, false, true);
    es(o.meta == -1 && o.porEnviar == -1 && o.falla > 18000, "sin respuesta en 10 s avisa y deja de insistir");
    o.Tocar(30000, true, false, 0), o.Enviada(30100, true, false);
    es(o.meta == -1 && o.falla > 30100, "si el modulo se niega, avisa");
    std::puts(fallas ? "orden: MAL" : "orden: todo bien");
    return fallas;
}
