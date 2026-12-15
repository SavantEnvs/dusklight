// Fuzzes dusklight's mod audio replacement WAV loader,
// dusk::mods::svc::audio_res::wsys::load_wav (src/dusk/mods/svc/audio_res/wave.cpp).
// A mod bundle supplies a .wav for a wave replacement; the mod loader reads the file and
// hands its bytes to load_wav (the container loader wsys.cpp picks for ".wav"). The fuzz
// input is that .wav file.
//
// Linked with: wave.cpp + wsys.cpp (SampleDataPcm16::be_swap) from the project and aurora's
// lib/logging.cpp. Definitions below replace globals that live in TUs of the full game:
//   - aurora::g_config (aurora/lib/aurora.cpp): zero-initialised like the game's, with a log
//     callback that drops messages so error logs don't flood the fuzzer's stderr.
//   - JASWaveInfo::one (libs/JSystem/src/JAudio2/JASDSPInterface.cpp): same value, 1.
#include <cstddef>
#include <cstdint>
#include <span>

#include <aurora/aurora.h>

#include "dusk/mod_loader.hpp"
#include "dusk/mods/loader/native_module.hpp"
#include "dusk/mods/svc/audio_res/wsys.hpp"

using namespace dusk::mods;
using namespace dusk::mods::svc::audio_res::wsys;

static void drop_log(AuroraLogLevel, const char*, const char*, unsigned int) {}

namespace aurora {
AuroraConfig g_config = [] {
    AuroraConfig c{};
    c.logCallback = drop_log;
    c.logLevel = LOG_DEBUG;  // still format every message, as the game does
    return c;
}();
}  // namespace aurora

DUSK_GAME_DATA u32 JASWaveInfo::one = 1;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    // load_wav only reads the mod (for its id in log messages), so one mod is kept for the
    // whole process; it is never destroyed (its destructor lives in the full mod loader).
    static LoadedMod* const mod = [] {
        auto* m = new LoadedMod();
        m->metadata.id = "fuzz_mod";
        return m;
    }();

    // A fresh slot per input: nothing written by load_wav survives to the next input.
    RuntimeWaveReplacementSlot slot{};
    slot.bundle_path = "res/fuzz.wav";

    ModResult res = load_wav(*mod, slot, std::span<u8 const>(data, size));
    if (res == MOD_OK && slot.data) {
        // Read back the converted samples.
        volatile uint8_t sink = 0;
        for (std::byte b : slot.data->get_data()) {
            sink ^= static_cast<uint8_t>(b);
        }
        (void)sink;
    }
    return 0;
}
