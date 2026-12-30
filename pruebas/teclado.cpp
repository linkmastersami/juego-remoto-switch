// El teclado del chat de la consola.
#include "../Source/Boton/source/teclado.hpp"
#include <cstdio>
static int fallas = 0;
static void es(bool bien, const char *caso)
{
    std::printf("%s: %s\n", bien ? "bien" : "FALLA", caso);
    fallas += !bien;
}
int main()
{
    Teclado t;
    es(t.rapidas && t.Pulsa() && t.texto == "¡Va!", "una respuesta rapida se envia con un boton");
    for (const auto &r : Teclado::Rapidas()) fallas += r.size() > Teclado::Maximo;
    t.Mueve(0, -1);
    es(t.fila == (int)Teclado::Rapidas().size() - 1, "la lista da la vuelta");
    t.Limpia(), t.Cambia();
    es(!t.rapidas && t.fila == 0 && t.columna == 0, "cambia a letras");
    t.Mueve(0, 1), t.Pulsa(), t.Pulsa();
    es(t.texto == "Qq", "la primera en mayuscula y las demas no");
    t.fila = 2, t.columna = 9, t.Pulsa();
    es(t.texto == "Qqñ", "tiene la ñ");
    t.Quita();
    es(t.texto == "Qq", "borra la ñ completa");
    t.fila = 4, t.columna = 2, t.Pulsa();
    t.fila = 0, t.columna = 1, t.Pulsa();
    es(t.texto == "Qqé", "acentos");
    t.fila = 4, t.columna = 4, t.Pulsa();
    es(t.texto == "Qqé ", "espacio");
    t.columna = 8;
    es(t.Pulsa(), "enviar");
    t.Limpia();
    es(!t.Pulsa(), "vacio no se envia");
    t.Escribe(" ");
    es(!t.Pulsa(), "solo espacios no se envia");
    t.Limpia();
    for (int i = 0; i < 300; i++) t.Escribe("ñ");
    es(t.texto.size() == 120, "no pasa del limite");
    for (int i = 0; i < 300; i++) t.Quita();
    es(t.texto.empty() && t.mayusculas, "borrar de mas no falla");
    bool dentro = true;
    unsigned azar = 1;
    for (int i = 0; i < 100000; i++)
    {
        azar = azar * 1103515245 + 12345;
        const int q = (azar >> 16) % 7;
        if (q < 4) t.Mueve(q == 0 ? 1 : q == 1 ? -1 : 0, q == 2 ? 1 : q == 3 ? -1 : 0);
        else if (q == 4) t.Cambia();
        else if (q == 5) t.Pulsa();
        else t.Quita();
        const int filas = t.rapidas ? (int)Teclado::Rapidas().size() : Teclado::Filas;
        dentro = dentro && t.fila >= 0 && t.fila < filas && t.columna >= 0 && t.columna < Teclado::Columnas && t.texto.size() <= Teclado::Maximo;
    }
    es(dentro, "nunca se sale del teclado");
    std::puts(fallas ? "teclado: MAL" : "teclado: todo bien");
    return fallas;
}
