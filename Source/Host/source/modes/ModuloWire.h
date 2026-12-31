// Copyright (C) 2026 Link Master Games - https://github.com/linkmastersami
// Part of Juego Remoto - Link Master Games. Free software under the GNU GPL version 2 (see LICENSE).
#pragma once
// The module stays as it was until the console restarts, even with its new file already on the SD. The app asks which one is running,
// so that it can keep saying that the restart is missing. A module from before this answers ERR_IPC_UNKCMD and hangs up.
// The same file is in modes/ and in HostProtocol/. LMG_MODULO goes up to LMG_NUMERO when Source/Host changes.
#define CMD_LMG_MODULO 118 // takes nothing; answers a u32
#define LMG_MODULO 10u
