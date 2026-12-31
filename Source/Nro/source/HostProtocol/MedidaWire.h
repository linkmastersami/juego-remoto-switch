// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games. Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
// Measuring the way between two consoles, inside the encrypted tunnel of Directo. The guest's letter says "mide" and so does the answer
// of a console that knows how. Then the guest sends echoes at a game's pace, and the room's console returns each one as it arrives:
// no picture, no sound, no controls. The same file is in modes/ and in HostProtocol/.
#define MEDIDA_ECO 9     // tunnel packet type: guest -> room; a u32 number and filling
#define MEDIDA_VUELTA 10 // the same bytes back
#define MEDIDA_BYTES 200 // about what a game sends each time
#define MEDIDA_MAX 1200  // longer ones are not returned
#define MEDIDA_POR_SEGUNDO 60
#define MEDIDA_SEGUNDOS 30
#define MEDIDA_TOPE_S 60 // the room's console stops by itself after this
