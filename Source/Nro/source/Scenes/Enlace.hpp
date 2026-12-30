// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games, based on OQB Remote Play (OH! QUÉ BACÁN) and NX Remote Play (ElectroTamp).
// Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
#include "../UI/qrcodegen.hpp"
#include <string>

// The room's link: opening it with a phone's camera, or reading it with the page's own scanner, fills in the ID and password.
// They go after the #, which browsers never send to the server.
namespace Enlace
{
inline std::string Sala(const std::string &id, const std::string &password)
{
    return "https://linkmastersami.github.io/juego-remoto/#s=" + id + password;
}
inline qrcodegen::QrCode Codigo(const std::string &id, const std::string &password)
{
    return qrcodegen::QrCode::encodeText(Sala(id, password).c_str(), qrcodegen::QrCode::Ecc::MEDIUM);
}
} // namespace Enlace
