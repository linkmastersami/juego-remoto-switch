// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games, based on OQB Remote Play (OH! QUÉ BACÁN) and NX Remote Play (ElectroTamp).
// Free software under the GNU GPL version 2 (see LICENSE).
#include "Chat.h"
#include "ChatCore.h"
#include "Viewers.h"

static Mutex g_mutex; // held only while copying
static ChatLibro g_libro;
static u32 g_oyen;

void Chat_Entra(void)
{
    mutexLock(&g_mutex);
    if (!g_oyen++)
        ChatOlvida(&g_libro); // what was said to others stays between them
    mutexUnlock(&g_mutex);
}
void Chat_Sale(void)
{
    mutexLock(&g_mutex);
    if (g_oyen)
        g_oyen--;
    mutexUnlock(&g_mutex);
}
u32 Chat_Ultimo(void)
{
    mutexLock(&g_mutex);
    const u32 ultimo = g_libro.ultimo;
    mutexUnlock(&g_mutex);
    return ultimo;
}
bool Chat_Anota(int slot, const u8 *texto, u32 n)
{
    ViewerInfo quien; // before the lock: it takes one of its own
    Viewers_Info(slot, &quien);
    mutexLock(&g_mutex);
    const bool ok = ChatAnota(&g_libro, (u8)slot, quien.name, texto, n);
    mutexUnlock(&g_mutex);
    return ok;
}
bool Chat_Escribe(const u8 *texto, u32 n)
{
    mutexLock(&g_mutex);
    const bool ok = g_oyen && ChatAnota(&g_libro, CHAT_CONSOLA, "", texto, n);
    mutexUnlock(&g_mutex);
    return ok;
}
bool Chat_Sigue(u32 despues, ChatLinea *out)
{
    mutexLock(&g_mutex);
    const bool hay = ChatSigue(&g_libro, despues, out);
    out->oyen = (u8)g_oyen;
    mutexUnlock(&g_mutex);
    return hay;
}
