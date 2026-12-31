# Cambios de Link Master Games

Base: OQB Remote Play `1.0.0-beta.2+oqb.9`, commit `604e1b988ee6c3ef93ee4a58e01596342a512fd7` de https://github.com/ohquebacan/NX-Remote-Play

## 1.2.0-prueba2 · sin publicar

- `modes/UdpmVideo.c`, `modes/PunchProbe.c`, `Network/StreamLoop.inc`: cada sesión abre su propio socket UDP. Si la app no se escucha a tiempo, la imagen empieza por TCP y durante un minuto se sigue buscando la vía rápida; al abrir, se cambia con una imagen completa.
- `modes/Reparto.h` (nuevo), `modes/Viewers.c`, `FilaVideo.h`, `net/delivery_control.h`: una consola atorada ya no baja la calidad de los demás a menos de 4 Mbps, no se le espera durante cinco segundos después de perder el hilo, y desde muy abajo la calidad sube más rápido.
- `Network/Playout.hpp`, `Network/PunchConnector.cpp`: en la misma red la app guarda cada imagen 20 ms más el margen del decodificador, como mucho, y vacía la fila que dejaba una ráfaga.
- `pruebas/reparto.cpp`, `espera.cpp` y `via_rapida.py` (nuevas).

## 1.2.0-prueba1 · sin publicar

- `MedidaWire.h`, `Network/Medida.hpp`, `Network/Medicion.cpp` y `Medicion.hpp` (nuevos), `modes/Directo.c`, `Network/Directo.cpp`, `Scenes/SceneHost.cpp`: botón «Medir el enlace entre las dos consolas». La app entra por el mismo túnel cifrado y manda 60 paquetes por segundo durante 30 segundos; el módulo de la otra consola los devuelve, sin video ni controles. Primer paso para jugar en local entre dos casas; todavía no toca ningún juego.
- `pruebas/medida.cpp` y `pruebas/enlace.py`: la cuenta, y el código real de los dos lados por una red imitada.

## 1.1.2 · 30 de diciembre de 2026

- `Source/Host/source/modes/Viewers.c` y `FilaVideo.h`: si una pantalla pierde el hilo, la petición de una imagen completa se repite hasta que la recibe. Antes se olvidaba si la otra acababa de pedir una, y quedaba congelada unos tres segundos.
- `ModuloWire.h` (nuevo), `ipc/ipc.c`, `Source/Nro`: la app pregunta qué módulo está corriendo y sigue avisando «Falta reiniciar» hasta que la consola se reinicie.
- `pruebas/fila.py` y `fila.c`: la prueba usa el código real de `Viewers.c` y comprueba que con el de la 1.1.0 sale la falla.

## 1.1.1 · 30 de diciembre de 2026

- `Source/Host/source/modes/Viewers.c` y `FilaVideo.h` (nuevo): con dos o tres pantallas a la vez, la que se atrasaba un cuadro perdía la imagen hasta el siguiente cuadro completo, y se turnaban. Ahora guarda en orden hasta 8 cuadros y el codificador la espera un momento (34 ms como mucho). Se prueba en `pruebas/fila.cpp`. El registro anota cuántas veces se atrasó cada pantalla.

## 1.1.0 · 29 de diciembre de 2026

- `Source/Host/source/modes/Chat.c`, `Chat.h`, `ChatCore.h` y `ChatWire.h` (nuevos), `modes/DirectoWeb.c`, `net/WebRtc.c`, `net/WebRtc.h`, `ipc/ipc.c`: chat entre la consola y quien juega desde la página, por un canal propio de la misma conexión. El módulo guarda en memoria los últimos 16 mensajes y los olvida cuando entra gente nueva a una sala vacía.
- `Source/Boton/source/panel.hpp` y `teclado.hpp` (nuevos): los mensajes salen en el botón flotante y se contestan desde un panel con respuestas rápidas y teclado.
- `Source/Host/source/hidplus/hidplus_log.cpp`: si la consola rechaza un mando, queda anotado en el registro.
- El módulo se compila con `.github/workflows/modulo.yml`: Atmosphère 1.12.3 y el mismo libnx.

## 1.0.4 · 29 de diciembre de 2026

- `Source/Boton/source/main.cpp`: mantener presionado el botón flotante dos segundos y soltarlo, o ZL + ZR + abajo durante un segundo, lo quita de la pantalla. Se vuelve a poner desde Ultrahand.

## 1.0.3 · 29 de diciembre de 2026

- `Source/Boton`: el botón abre o cierra la sala en lugar de pausar a los jugadores. Qué hace cada toque está en `orden.hpp` (nuevo) y se prueba en `pruebas/orden.cpp`.

## 1.0.2 · 29 de diciembre de 2026

- `Source/Boton`: tocar el botón (o ZL + ZR + −) ya no deja un ciclo sin descanso que trababa la consola. La espera entre consultas al módulo está en `ritmo.hpp` (nuevo) y se prueba en `pruebas/ritmo.cpp`.

## 1.0.1 · 29 de diciembre de 2026

- `Scenes/SceneHost.cpp` y `Scenes/Enlace.hpp` (nuevo): la sala muestra un código QR que abre la página propia con el ID y la clave.
- `UI/qrcodegen.cpp` y `qrcodegen.hpp` (nuevos): QR Code generator library, de Project Nayuki, licencia MIT, sin cambios (commit `9a217d4`).

## 1.0.0 · 29 de diciembre de 2026

- `Source/Boton/` (nuevo): botón flotante que muestra si la sala está abierta y quién juega, y pausa o reactiva los botones de los jugadores.
- `Source/Nro/source/Network/UpdateCheck.cpp`, `UpdateCheck.hpp` y `Manifiesto.hpp` (nuevo): la app baja su versión nueva de este repositorio, comprueba tamaño y SHA-256 y se cambia sola al cerrarse. Guarda la anterior como `.anterior`. También instala y repara el botón flotante.
- `Source/Nro/source/main.cpp`, `Scenes/SceneHost.cpp`, `Scenes/Scenes.hpp`: avisos de la actualización, nombre propio, créditos a los dos proyectos y dirección de la página propia.
- `Source/Nro/icon.jpg`, `Makefile`, `UI/UI.cpp`, `Network/LogExport.cpp`: ícono, nombre y versión propios.
- `Source/version.mk`, `pruebas/`, `.github/workflows/` (nuevos): versión, pruebas y compilación.
- Se quitaron las partes que esta versión no compila: Android, escritorio, Mac, servidor y cámara virtual. Siguen en el proyecto base.
- `Source/Host` y `Source/Donor` no cambiaron y no se publican aquí.
