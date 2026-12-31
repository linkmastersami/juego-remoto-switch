// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games. Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
#include "Medida.hpp"
#include <string>

// Joins the room of another console only to measure the way there (HostProtocol/MedidaWire.h).
namespace Network::Medicion
{
enum class Paso
{
    Nada,
    Buscando,  // the letter is on its way
    Enlazando, // answered; opening the tunnel
    Midiendo,
    Lista,
    Error
};
enum class Falla
{
    Ninguna,
    Nadie,   // no answer to that code
    Llena,
    Vieja,   // the other console runs a module that cannot measure
    Cerrado, // no direct way between the two connections
    Corte    // it ended before there was enough to measure
};
struct Estado
{
    Paso paso = Paso::Nada;
    Falla falla = Falla::Ninguna;
    float avance = 0; // 0..1 while measuring
    bool enCasa = false;
    ::Medida::Resultado r; // so far, or the final one
};
void Empieza(const std::string &id, const std::string &password);
void Para(); // also forgets the result; waits for its thread
Estado Mira();
} // namespace Network::Medicion
