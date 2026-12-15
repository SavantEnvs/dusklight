// Fuzzes dusklight's save import, dusk::save_manager::read_artifact (src/dusk/save_manager.cpp):
// the call the save manager makes on a file the user picks to import. It sniffs the format and
// reads a .dusksave (a zip read with miniz from memory: entry count limit, save.json metadata via
// nlohmann, save.gci, per-mod mods/<id>.json sidecars with id/path checks), a bare GCI (header and
// block count checks) or a raw memory-card image (size and header checksum check).
//
// On success the parsed GCI header is checked against a fixed disc identity with
// disc_compatibility, as the import dialog does. extract_raw_saves is not called: for GCI and
// .dusksave artifacts it returns "not a raw card image" at once, and for raw images it hands the
// file to aurora's memory-card library (extern/aurora/lib/card), which is a separate upstream.
//
// The API takes a path, so each input is written to a fresh mkstemp() file under $TMPDIR
// (default /tmp) and removed afterwards.
#include <cstdint>
#include <cstdlib>
#include <string>
#include <unistd.h>

#include "dusk/save_manager.hpp"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    const char* tmp = getenv("TMPDIR");
    std::string path = std::string(tmp && *tmp ? tmp : "/tmp") + "/fuzz_save_XXXXXX";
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

    namespace sm = dusk::save_manager;
    auto artifact = sm::read_artifact(path);
    if (artifact && artifact.value.kind != sm::ArtifactKind::Raw) {
        const sm::SaveIdentity identity{.maker = "01", .game = "GZ2E", .saveName = "gczelda2"};
        (void)sm::disc_compatibility(artifact.value.header, identity);
    }

    unlink(path.c_str());
    return 0;
}
