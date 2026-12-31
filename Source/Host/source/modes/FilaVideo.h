// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto, based on OQB Remote Play and NX Remote Play. Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
#include <stdint.h>
#include <stdbool.h>
// How several viewers share one encoder. The pace is the fastest one's; the others used to lose the picture as soon as they were one
// frame late, until the next complete picture (one per second at most). Whoever that was could change with every complete picture: one
// screen smooth and the other frozen, by turns. Now a late one keeps its frames in order for a moment, and the encoder gives it a
// little time to catch up. Tested in pruebas/fila.cpp.
#define FILA_MAX 8u                 // frames that may wait for a viewer besides the one it is sending
#define FILA_ATRASO 2u              // from here on the encoder waits for it
#define FILA_ESPERA_NS 34000000ULL  // since the last frame at most: somebody with a bad connection never takes the others under ~30 per second

typedef enum
{
    Fila_Mete,      // behind the ones that wait
    Fila_VaciaMete, // it starts again from this one, a complete picture
    Fila_Vacia,     // too late: nothing until a complete picture, which has to be asked for
    Fila_Tira       // it is still waiting for a complete picture
} FilaQue;

// `cabe`: this frame fits behind the ones that wait. `esperaEntera`: the viewer can only start with a complete picture.
static inline FilaQue FilaDecide(uint32_t esperan, bool cabe, bool esperaEntera, bool entera)
{
    if (esperaEntera)
        return entera ? Fila_VaciaMete : Fila_Tira;
    if (esperan < FILA_MAX && cabe)
        return Fila_Mete;
    return entera ? Fila_VaciaMete : Fila_Vacia;
}
// The frames that wait are always consecutive: the oldest one's number, from the newest one's.
static inline uint64_t FilaTurno(uint64_t ultimo, uint32_t quedan)
{
    return ultimo - quedan;
}
// The least time between two complete pictures asked for because somebody lost the thread. The request is repeated until that viewer has
// one: forgetting it left the screen frozen until the browser itself complained, three seconds later. A viewer that keeps falling behind
// asks less often, because everybody pays for a complete picture.
static inline uint64_t FilaPausa(uint32_t seguidas)
{
    return 300000000ULL << (seguidas < 3 ? seguidas : 3); // 0.3, 0.6, 1.2 and 2.4 s
}
// Whoever was left behind anyway is not waited for during a while: with a viewer that cannot keep up, waiting only slows the others.
#define FILA_CASTIGO_NS 5000000000ULL
static inline bool FilaAguanta(uint32_t esperan, uint64_t desdeUltimoNs, uint64_t desdeTardeNs)
{
    return esperan >= FILA_ATRASO && desdeUltimoNs < FILA_ESPERA_NS && desdeTardeNs >= FILA_CASTIGO_NS;
}
