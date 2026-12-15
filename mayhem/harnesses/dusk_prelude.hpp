// Stand-in for include/dusk_pch.hpp (the game's precompiled header) for the standalone
// fuzz build: the real PCH pulls in every game header and Tracy, while the mod audio
// loader only needs the base typedefs, the endian helpers and dusk::ConfigVar (which
// upstream gets from dusk/settings.h through the PCH), and dolphin/os.h for OSPanic (CRASH()).
#pragma once
#include <cstring>
#include <cmath>
#include <span>
#include <string>
#include <vector>
#include "dolphin/types.h"
#include "global.h"
#include "helpers/endian.h"
#include "dolphin/os.h"
#include "dusk/config_var.hpp"

namespace dusk {
using config::ConfigVar;
using config::ActionBindConfigVar;
}  // namespace dusk
