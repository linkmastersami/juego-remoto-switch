#include "../Source/Nro/source/Scenes/Enlace.hpp"
#include <cstdio>
int main()
{
    const auto qr = Enlace::Codigo("AB2CD", "9XYZ7");
    if (qr.getSize() != 33) { std::printf("FALLA: mide %d y la pantalla espera 33\n", qr.getSize()); return 1; }
    for (int y = 0; y < 33; ++y)
    {
        std::printf("QR:");
        for (int x = 0; x < 33; ++x)
            std::putchar(qr.getModule(x, y) ? '1' : '0');
        std::putchar('\n');
    }
}
