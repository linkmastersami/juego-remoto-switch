// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games, based on OQB Remote Play (OH! QUÉ BACÁN) and NX Remote Play (ElectroTamp).
// Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
// The chat without the console: what a message may contain and which ones are kept. Tested on a PC (pruebas/chat.cpp).
#include "ChatWire.h"
#include <stdbool.h>
#include <string.h>

#define CHAT_GUARDA 16

typedef struct
{
    ChatLinea linea[CHAT_GUARDA];
    uint32_t ultimo; // never goes back while the console is on
} ChatLibro;

// Copies whole, valid UTF-8 letters while they fit, without control characters or spaces at the ends. Returns the length.
static inline uint32_t ChatLimpia(char *out, uint32_t size, const uint8_t *in, uint32_t n)
{
    uint32_t len = 0, fin = 0;
    for (uint32_t i = 0; i < n && in[i];)
    {
        const uint8_t c = in[i];
        const uint32_t k = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
        bool bien = k && i + k <= n;
        for (uint32_t j = 1; bien && j < k; j++)
            bien = (in[i + j] & 0xC0) == 0x80;
        if (bien && k == 3)
            bien = !(c == 0xE0 && in[i + 1] < 0xA0) && !(c == 0xED && in[i + 1] >= 0xA0);
        if (bien && k == 4)
            bien = !(c == 0xF0 && in[i + 1] < 0x90) && !(c == 0xF4 && in[i + 1] >= 0x90);
        if (!bien)
        {
            i++;
            continue;
        }
        const bool control = c < 0x20 || c == 0x7F || (c == 0xC2 && in[i + 1] < 0xA0) ||
                             (c == 0xE2 && in[i + 1] == 0x80 && ((in[i + 2] >= 0x8B && in[i + 2] <= 0x8F) || (in[i + 2] >= 0xA8 && in[i + 2] <= 0xAE)));
        const bool espacio = c == ' ' || control;
        if (espacio ? len == 0 : false)
        {
            i += k;
            continue;
        }
        if (len + (espacio ? 1 : k) >= size)
            break;
        if (espacio)
            out[len++] = ' ';
        else
        {
            memcpy(out + len, in + i, k);
            len += k;
            fin = len;
        }
        i += k;
    }
    memset(out + fin, 0, size - fin);
    return fin;
}
// False when nothing is left of the text.
static inline bool ChatAnota(ChatLibro *l, uint8_t de, const char *nombre, const uint8_t *texto, uint32_t n)
{
    ChatLinea x;
    memset(&x, 0, sizeof(x));
    if (!ChatLimpia(x.texto, sizeof(x.texto), texto, n))
        return false;
    ChatLimpia(x.nombre, sizeof(x.nombre), (const uint8_t *)nombre, (uint32_t)strlen(nombre));
    x.de = de;
    x.id = ++l->ultimo;
    l->linea[x.id % CHAT_GUARDA] = x;
    return true;
}
// The oldest one kept after `despues`. False when there is none.
static inline bool ChatSigue(const ChatLibro *l, uint32_t despues, ChatLinea *out)
{
    memset(out, 0, sizeof(*out));
    out->ultimo = l->ultimo;
    if (despues > l->ultimo)
        despues = 0; // the console was restarted
    uint32_t id = l->ultimo >= CHAT_GUARDA ? l->ultimo - CHAT_GUARDA + 1 : 1;
    if (id <= despues)
        id = despues + 1;
    for (; id <= l->ultimo; id++)
        if (l->linea[id % CHAT_GUARDA].id == id)
        {
            *out = l->linea[id % CHAT_GUARDA];
            out->ultimo = l->ultimo;
            return true;
        }
    return false;
}
static inline void ChatOlvida(ChatLibro *l)
{
    memset(l->linea, 0, sizeof(l->linea));
}
