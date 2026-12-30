#include "../Source/Nro/source/Network/Manifiesto.hpp"
#include <cstdlib>
#define VER(c) do { if (!(c)) { std::printf("FALLA linea %d: %s\n", __LINE__, #c); std::exit(1); } } while (0)
static void Escribe(const char *p, const char *t) { FILE *f = std::fopen(p, "wb"); std::fputs(t, f); std::fclose(f); }
static std::string Lee(const char *p) { char b[64] = {}; FILE *f = std::fopen(p, "rb"); if (!f) return "<no>"; std::fread(b, 1, 63, f); std::fclose(f); return b; }
int main()
{
    using namespace Manifiesto;
    const std::string sha(64, 'a'), cab = "LMG-ACTUALIZACION 1\nversion 2 1.0.1\n", app = "app " + sha + " 10 v2/a.nro\n";
    Lista l;
    VER(Leer(cab + app + "archivo " + sha + " 5 v2/b.ovl switch/.overlays/Juego-Remoto-LMG.ovl 0\nfuturo x\n", l));
    VER(l.numero == 2 && l.nombre == "1.0.1" && l.archivos.size() == 2 && l.archivos[0].destino.empty() && l.archivos[1].bytes == 5);
    VER(Leer("LMG-ACTUALIZACION 1\r\nversion 2 1.0.1\r\n" + app, l));
    VER(!Leer("", l)); VER(!Leer("<html>404</html>", l)); VER(!Leer(cab, l)); VER(!Leer(cab + app + app, l));
    VER(!Leer("LMG-ACTUALIZACION 2\nversion 2 1\n" + app, l));
    VER(!Leer(cab + "app abc 10 v2/a.nro\n", l)); VER(!Leer(cab + "app " + sha + " 0 v2/a.nro\n", l));
    VER(!Leer(cab + "app " + sha + " 99999999999 v2/a.nro\n", l)); VER(!Leer(cab + "app " + sha + " 10 ../a.nro\n", l));
    for (const char *d : {"atmosphere/package3", "switch/otra.nro", "../x", "/switch/x", "switch/.overlays/../x"})
        VER(!Leer(cab + app + "archivo " + sha + " 5 v2/b " + d + " 0\n", l));
    // changing files
    std::remove("p.nro"); std::remove("p.nro.anterior"); std::remove("p.nuevo");
    Escribe("p.nro", "uno"); VER(!Colocar("p.nuevo", "p.nro")); VER(Lee("p.nro") == "uno");
    Escribe("p.nuevo", "dos"); VER(Colocar("p.nuevo", "p.nro")); VER(Lee("p.nro") == "dos" && Lee("p.nro.anterior") == "uno" && !Existe("p.nuevo"));
    Escribe("p.nuevo", "tres"); VER(Colocar("p.nuevo", "p.nro")); VER(Lee("p.nro") == "tres" && Lee("p.nro.anterior") == "dos");
    std::remove("p.nro"); std::remove("p.nro.anterior"); Escribe("p.nuevo", "x"); VER(Colocar("p.nuevo", "p.nro")); VER(Lee("p.nro") == "x");
    std::remove("p.nro");
    std::puts("actualizador: todo bien");
}
