# Juego Remoto · Link Master Games

Comparte tu Nintendo Switch con un amigo y que juegue desde su celular o su PC. Es la versión de **Link Master Games**, basada en [OQB Remote Play](https://github.com/ohquebacan/NX-Remote-Play), de **OH! QUÉ BACÁN**, que a su vez se basa en [NX Remote Play](https://github.com/ElectroTamp/NX-Remote-Play), de **ElectroTamp**. No es un proyecto oficial de ninguno de los dos.

- **Página para jugar:** https://linkmastersami.github.io/juego-remoto/
- **App de la Switch** (`switch/Juego-Remoto-LMG.nro`): se actualiza sola desde la rama `publicado`.
- **Botón flotante** (`switch/.overlays/Juego-Remoto-LMG.ovl`): se abre desde el menú de Ultrahand. Muestra si la sala está abierta y quién juega, y la abre o la cierra (y desconecta a quien esté) con un toque o con **ZL + ZR + −**. Si alguien está jugando pide un segundo toque para cerrar. Mantenerlo presionado, o **ZL + ZR + +**, abre el chat. Mantenerlo dos segundos, o **ZL + ZR + abajo**, lo quita de la pantalla.

Necesita el módulo de OQB Remote Play ya instalado en una Switch con Atmosphère. El botón necesita además nx-ovlloader y Ultrahand.

Los cambios están en [CAMBIOS-LMG.md](CAMBIOS-LMG.md) y [CAMBIOS-OQB.md](CAMBIOS-OQB.md); el texto original está en [README-OQB.md](README-OQB.md). La compilación completa está en [.github/workflows/compilar.yml](.github/workflows/compilar.yml).

## Créditos y licencia

- NX Remote Play, de ElectroTamp, y OQB Remote Play, de OH! QUÉ BACÁN (GPL-2.0).
- [libultrahand](https://github.com/ppkantorski/libultrahand), de ppkantorski, y libtesla, de WerWolv (GPL-2.0).
- [QR Code generator library](https://github.com/nayuki/QR-Code-generator), de Project Nayuki (MIT).
- [Status Monitor Overlay](https://github.com/ppkantorski/Status-Monitor-Overlay), de masagrator y ppkantorski (GPL-2.0): de ahí viene la forma de dejar un aviso sobre el juego sin quitarle los controles.

Todo se comparte con la misma licencia, [GPL-2.0](LICENSE), y sin garantía.
