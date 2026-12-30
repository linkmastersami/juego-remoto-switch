// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games, based on OQB Remote Play (OH! QUÉ BACÁN) and NX Remote Play (ElectroTamp).
// Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
#include <stdint.h>

// The chat between the console and the guests that play from the page. Shared by the module (modes/Chat.c), which keeps the last
// messages, and the button (Source/Boton), which shows and writes them. A module without chat answers ERR_IPC_UNKCMD and hangs up.
#define CMD_CHAT_LEER 116     // takes a u32, the last message seen; answers a ChatLinea with the next one, id 0 when there are no more
#define CMD_CHAT_ESCRIBIR 117 // takes CHAT_TEXTO bytes, a text that ends in 0; an error when nobody would read it

#define CHAT_TEXTO 124
#define CHAT_NOMBRE 36
#define CHAT_CONSOLA 255

typedef struct
{
    uint32_t id;
    uint32_t ultimo; // the newest message there is
    uint8_t de;      // the guest's place, or CHAT_CONSOLA
    uint8_t oyen;    // guests connected with a page that has chat
    uint8_t pad[2];
    char nombre[CHAT_NOMBRE];
    char texto[CHAT_TEXTO];
} ChatLinea;
