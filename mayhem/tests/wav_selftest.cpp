// Known-answer tests for dusklight's mod WAV loader (wsys::load_wav, wave.cpp), built with
// the project's normal flags by mayhem/build.sh and run by mayhem/test.sh. Each case prints
// "PASS <name>" or "FAIL <name>: <why>"; test.sh counts those lines.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <vector>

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
    return c;
}();
}  // namespace aurora
DUSK_GAME_DATA u32 JASWaveInfo::one = 1;

static int g_failed = 0;
static void report(const char* name, bool ok, const std::string& why) {
    if (ok) {
        std::printf("PASS %s\n", name);
    } else {
        std::printf("FAIL %s: %s\n", name, why.c_str());
        g_failed++;
    }
}

static void put16(std::vector<u8>& v, uint16_t x) { v.push_back(x & 0xff); v.push_back(x >> 8); }
static void put32(std::vector<u8>& v, uint32_t x) { put16(v, x & 0xffff); put16(v, x >> 16); }
static void tag(std::vector<u8>& v, const char* t) { v.insert(v.end(), t, t + 4); }

// RIFF/WAVE with one fmt chunk (channels/format/bits given) and one data chunk.
static std::vector<u8> make_wav(uint16_t fmtTag, uint16_t channels, uint16_t bits, uint32_t rate,
                                const std::vector<int16_t>& samples) {
    std::vector<u8> body;
    tag(body, "WAVE");
    tag(body, "fmt "); put32(body, 16);
    put16(body, fmtTag); put16(body, channels); put32(body, rate);
    put32(body, rate * channels * bits / 8); put16(body, channels * bits / 8); put16(body, bits);
    tag(body, "data"); put32(body, samples.size() * 2);
    for (int16_t s : samples) put16(body, static_cast<uint16_t>(s));
    std::vector<u8> f;
    tag(f, "RIFF"); put32(f, body.size());
    f.insert(f.end(), body.begin(), body.end());
    return f;
}

static ModResult run(LoadedMod const& mod, RuntimeWaveReplacementSlot& slot, std::vector<u8> const& f) {
    slot = RuntimeWaveReplacementSlot{};
    slot.bundle_path = "res/test.wav";
    return load_wav(mod, slot, std::span<u8 const>(f.data(), f.size()));
}

static std::vector<uint16_t> samples_of(RuntimeWaveReplacementSlot const& slot) {
    std::vector<uint16_t> out;
    if (!slot.data) return out;
    auto bytes = slot.data->get_data();
    out.resize(bytes.size() / 2);
    std::memcpy(out.data(), bytes.data(), out.size() * 2);
    return out;
}

int main(int argc, char** argv) {
    static LoadedMod* const mod = new LoadedMod();
    mod->metadata.id = "selftest";
    RuntimeWaveReplacementSlot slot;

    {   // valid mono PCM16: rate, count, format and big-endian sample conversion
        std::vector<int16_t> in = {0, 1000, -1000, 32767, -32768, 1, 0x1234};
        ModResult r = run(*mod, slot, make_wav(1, 1, 16, 22050, in));
        auto s = samples_of(slot);
        bool ok = r == MOD_OK && slot.sample_rate == 22050.0f && slot.sample_count == in.size()
            && slot.format == AUDIO_WAVE_FORMAT_PCM16 && s.size() == in.size();
        for (size_t i = 0; ok && i < in.size(); i++) {
            uint16_t le = static_cast<uint16_t>(in[i]);
            ok = s[i] == static_cast<uint16_t>((le >> 8) | (le << 8));
        }
        report("pcm16_mono_known_samples", ok,
               "res=" + std::to_string(r) + " count=" + std::to_string(slot.sample_count));
    }
    {   // not a RIFF file
        std::vector<u8> f = make_wav(1, 1, 16, 8000, {1, 2});
        f[0] = 'X';
        report("not_riff_unsupported", run(*mod, slot, f) == MOD_UNSUPPORTED && !slot.data, "");
    }
    {   // RIFF but not WAVE
        std::vector<u8> f = make_wav(1, 1, 16, 8000, {1, 2});
        std::memcpy(&f[8], "AVI ", 4);
        report("not_wave_unsupported", run(*mod, slot, f) == MOD_UNSUPPORTED, "");
    }
    report("stereo_rejected", run(*mod, slot, make_wav(1, 2, 16, 8000, {1, 2})) == MOD_INVALID_ARGUMENT, "");
    report("float_rejected", run(*mod, slot, make_wav(3, 1, 16, 8000, {1, 2})) == MOD_INVALID_ARGUMENT, "");
    report("pcm8_rejected", run(*mod, slot, make_wav(1, 1, 8, 8000, {1, 2})) == MOD_INVALID_ARGUMENT, "");
    {   // RIFF size larger than the file
        std::vector<u8> f = make_wav(1, 1, 16, 8000, {1, 2});
        f[4] = 0xff; f[5] = 0xff;
        report("riff_size_too_big", run(*mod, slot, f) == MOD_INVALID_ARGUMENT, "");
    }
    report("empty_data_rejected", run(*mod, slot, make_wav(1, 1, 16, 8000, {})) == MOD_INVALID_ARGUMENT, "");
    report("short_input", run(*mod, slot, std::vector<u8>{'R', 'I', 'F', 'F'}) == MOD_UNSUPPORTED, "");

    // The sample mod's real replacement file (mods/audio_mod/res/go.wav): 48 kHz mono, a LIST
    // chunk between fmt and data, 31368 samples; checksum of the big-endian samples.
    if (argc > 1) {
        std::ifstream in(argv[1], std::ios::binary);
        std::vector<u8> f((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        ModResult r = run(*mod, slot, f);
        auto s = samples_of(slot);
        uint32_t sum = 0;
        for (uint16_t x : s) sum += x;
        report("audio_mod_go_wav",
               r == MOD_OK && slot.sample_rate == 48000.0f && slot.sample_count == 31368
                   && sum == 1020692514u && s.size() > 100 && s[100] == 0x0300,
               "res=" + std::to_string(r) + " count=" + std::to_string(slot.sample_count)
                   + " sum=" + std::to_string(sum));
    } else {
        report("audio_mod_go_wav", false, "no path given");
    }
    return g_failed ? 1 : 0;
}
