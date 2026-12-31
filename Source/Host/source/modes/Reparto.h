// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto, based on OQB Remote Play and NX Remote Play. Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
#include <stdint.h>
#include <stdbool.h>
// One encoder makes the picture for every viewer, so all of them get the same quality. It used to be the slowest one's: a console with a
// bad moment took the picture of the others down to 128 kbps. Now it cannot take them under this while somebody else can take more: it
// loses some pictures itself instead (FilaVideo.h). A browser is different: it measures what its connection really takes.
#define REPARTO_PISO_BPS 4000000u

typedef struct
{
    uint32_t limite; // what this viewer takes
    bool web;
} RepartoPantalla;

static inline uint32_t RepartoMeta(const RepartoPantalla *p, uint32_t n, uint32_t techo)
{
    uint32_t mejor = 0, meta = techo;
    for (uint32_t i = 0; i < n; i++)
        if (p[i].limite > mejor)
            mejor = p[i].limite;
    const uint32_t piso = mejor < REPARTO_PISO_BPS ? mejor : REPARTO_PISO_BPS;
    for (uint32_t i = 0; i < n; i++)
    {
        const uint32_t suyo = !p[i].web && p[i].limite < piso ? piso : p[i].limite;
        if (suyo < meta)
            meta = suyo;
    }
    return meta;
}
