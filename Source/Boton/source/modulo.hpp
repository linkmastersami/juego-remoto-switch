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
    bool entregada = false; // it received the order to open or close the room
    bool aceptada = false;  // and it did not refuse
    HostingSnapshot sala = {};
    ViewerInfo jugadores[VIEWER_INFO_SLOTS] = {};
};

// orden 1: open the room; 0: close it; -1: only ask.
inline Estado Visitar(int orden)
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
            // The first question tells whether it is attending us: it closes the visit when the app is already in.
            bool ok = R_SUCCEEDED(serviceDispatchOut(&service, CMD_GET_HOSTING_STATE, out.sala));
            if (ok && orden >= 0)
            {
                const u32 on = orden ? 1 : 0;
                out.entregada = true;
                out.aceptada = R_SUCCEEDED(serviceDispatchIn(&service, CMD_SET_HOSTING_ENABLED, on));
                // Closing only keeps new players out: those already in are sent home one by one.
                for (u32 slot = 0; out.aceptada && !orden && slot < VIEWER_INFO_SLOTS; ++slot)
                {
                    ViewerInfo viewer = {};
                    if (R_SUCCEEDED(serviceDispatchInOut(&service, CMD_GET_VIEWER, slot, viewer)) && viewer.present)
                        serviceDispatchIn(&service, CMD_KICK_VIEWER, slot);
                }
                ok = R_SUCCEEDED(serviceDispatchOut(&service, CMD_GET_HOSTING_STATE, out.sala));
            }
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
