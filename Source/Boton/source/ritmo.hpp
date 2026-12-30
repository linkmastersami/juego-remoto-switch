// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games, based on OQB Remote Play (OH! QUÉ BACÁN) and NX Remote Play (ElectroTamp).
// Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
#include <atomic>

// The rest between two visits to the module. It ALWAYS rests at least one step, whatever happens: a loop without rest here
// takes the processor core the system itself runs on, and the whole console stops answering (version 1.0.0 and 1.0.1).
namespace Ritmo
{
constexpr int StepMs = 100;
// Rests ms; a tap (hurry) shortens it to the step it is in.
template <class Rest> void Descansa(int ms, std::atomic<bool> &hurry, const std::atomic<bool> &run, Rest rest)
{
    int rested = 0;
    do
    {
        rest(StepMs);
        rested += StepMs;
    } while (rested < ms && run && !hurry.exchange(false));
}
} // namespace Ritmo
