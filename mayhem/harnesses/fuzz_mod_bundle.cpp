// Fuzzes dusklight's mod package validation, dusk::mods::inspect_mod_bundle
// (src/dusk/mods/loader/manifest.cpp): the call the mod manager makes on a .dusk package the
// user adds. It opens the zip (ModBundleZip -> archive::ZipArchive, miniz central directory and
// entry reads), parses mod.json (nlohmann), validates the id, resolves icon/banner paths, parses
// the "runtime" version pin and scans the entry names for a native library.
//
// The API takes a path, so each input is written to a fresh mkstemp() file under $TMPDIR
// (default /tmp) and removed afterwards.
#include <cstdint>
#include <cstdlib>
#include <string>
#include <unistd.h>

#include "dusk/mod_loader.hpp"
#include "dusk/mods/loader/native_module.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    const char* tmp = getenv("TMPDIR");
    std::string path = std::string(tmp && *tmp ? tmp : "/tmp") + "/fuzz_mod_XXXXXX";
    int fd = mkstemp(path.data());
    if (fd < 0) {
        return 0;
    }
    size_t off = 0;
    while (off < size) {
        ssize_t w = write(fd, data + off, size - off);
        if (w <= 0) {
            break;
        }
        off += static_cast<size_t>(w);
    }
    close(fd);

    dusk::mods::ModMetadata meta;
    std::string error;
    bool hasNative = false;
    dusk::mods::inspect_mod_bundle(path, meta, error, &hasNative);

    unlink(path.c_str());
    return 0;
}
