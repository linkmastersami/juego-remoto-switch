// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games, based on OQB Remote Play (OH! QUÉ BACÁN) and NX Remote Play (ElectroTamp).
// Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
#include <cstdint>

// What a tap on the button means and what became of it. Times are in milliseconds.
struct Orden
{
    enum class Toque
    {
        Nada,
        Confirmar, // someone is playing: closing needs a second tap
        Abrir,
        Cerrar
    };
    static constexpr uint64_t Confirmacion = 4000, Espera = 10000, Aviso = 5000;

    int porEnviar = -1; // for the module: 1 open, 0 close, -1 nothing
    int meta = -1;      // what the room is changing to, -1 nothing
    uint64_t limite = 0, confirma = 0, falla = 0;

    Toque Tocar(uint64_t now, bool lista, bool abierta, int jugadores)
    {
        if (!lista || meta >= 0)
            return Toque::Nada; // the module has not answered, or it is still doing the last one
        if (abierta && jugadores > 0 && now >= confirma)
        {
            confirma = now + Confirmacion;
            return Toque::Confirmar;
        }
        confirma = falla = 0;
        porEnviar = meta = abierta ? 0 : 1;
        limite = now + Espera;
        return abierta ? Toque::Cerrar : Toque::Abrir;
    }
    // After a visit that carried the order. Not delivered (the app was using the module): the next visit tries again.
    void Enviada(uint64_t now, bool entregada, bool aceptada)
    {
        if (entregada)
            porEnviar = -1;
        if (entregada && !aceptada)
            Falla(now);
    }
    void Estado(uint64_t now, bool contesta, bool abierta)
    {
        if (meta < 0)
            return;
        if (contesta && porEnviar < 0 && abierta == (meta == 1))
            meta = -1;
        else if (now >= limite)
            Falla(now);
    }

private:
    void Falla(uint64_t now)
    {
        porEnviar = meta = -1;
        falla = now + Aviso;
    }
};
