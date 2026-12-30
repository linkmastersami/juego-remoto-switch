// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games, based on OQB Remote Play (OH! QUÉ BACÁN) and NX Remote Play (ElectroTamp).
// Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
#include <cstring>
#include <switch.h>
extern "C"
{
#include "HostProtocol/defines.h"
#include "HostProtocol/HostingSnapshot.h"
#include "HostProtocol/ViewersWire.h"
}

// The module that shares this console. It attends one program at a time, so every question is a short visit: the app
// (Juego Remoto) can also ask while the button is on the screen.
namespace Modulo
{
inline bool Encendido()
{
    // smGetService waits forever for a service that does not exist: ask Atmosphère first.
    SmServiceName name = {};
    std::memcpy(name.name, "nxremote", 8);
    bool there = false;
    return R_SUCCEEDED(tipcDispatchInOut(smGetServiceSessionTipc(), 65100, name, there)) && there;
}

struct Estado
{
    bool encendido = false; // the module exists
    bool contesta = false;  // it answered this time (the app may have been using it)
    bool frenado = false;   // it accepted the pause
    HostingSnapshot sala = {};
    ViewerInfo jugadores[VIEWER_INFO_SLOTS] = {};
};

// pausa 1: ignore the players' buttons (the module forgets it after 3 seconds: it has to be repeated); 0: let them play; -1: nothing.
inline Estado Visitar(int pausa)
{
    Estado out;
    if (R_FAILED(smInitialize()))
        return out;
    Service service = {};
    if (Encendido())
    {
        out.encendido = true;
        if (R_SUCCEEDED(smGetService(&service, "nxremote")))
        {
            bool ok = true;
            if (pausa >= 0)
            {
                const u32 front = pausa ? 1 : 0;
                ok = R_SUCCEEDED(serviceDispatchIn(&service, CMD_NRO_FRONT, front));
                out.frenado = ok && pausa;
            }
            ok = ok && R_SUCCEEDED(serviceDispatchOut(&service, CMD_GET_HOSTING_STATE, out.sala));
            for (u32 slot = 0; ok && slot < VIEWER_INFO_SLOTS; ++slot)
                ok = R_SUCCEEDED(serviceDispatchInOut(&service, CMD_GET_VIEWER, slot, out.jugadores[slot]));
            out.contesta = ok;
            serviceClose(&service);
        }
    }
    smExit();
    return out;
}
} // namespace Modulo
