// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games, based on OQB Remote Play (OH! QUÉ BACÁN) and NX Remote Play (ElectroTamp).
// Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
#include "ChatWire.h"
#include <switch.h>

void Chat_Entra(void); // a page with chat came in. The first one finds an empty chat
void Chat_Sale(void);
u32 Chat_Ultimo(void);
bool Chat_Anota(int slot, const u8 *texto, u32 n);
bool Chat_Escribe(const u8 *texto, u32 n); // from the console. False: nobody would read it, or there is nothing to say
bool Chat_Sigue(u32 despues, ChatLinea *out);
