// Known-answer tests for dusklight's save import (dusk::save_manager::read_artifact), built with
// normal flags by mayhem/build.sh and run by mayhem/test.sh on the committed files in
// mayhem/fuzz_read_artifact/testsuite. Prints "PASS <name>" / "FAIL <name>: <why>".
#include <cstdio>
#include <string>

#include "dusk/save_manager.hpp"

namespace sm = dusk::save_manager;

static int g_failed = 0;
static void report(const char* name, bool ok, const std::string& why) {
    if (ok) {
        std::printf("PASS %s\n", name);
    } else {
        std::printf("FAIL %s: %s\n", name, why.c_str());
        g_failed++;
    }
}

static std::string describe(const sm::ValueResult<sm::Artifact>& r) {
    const auto& a = r.value;
    return "ok=" + std::to_string(r.result.ok) + " kind=" + std::to_string(static_cast<int>(a.kind)) +
           " game=" + a.header.game + " maker=" + a.header.maker + " name=" + a.header.saveName +
           " blocks=" + std::to_string(a.header.blockCount) + " gci=" + std::to_string(a.gci.size()) +
           " mods=" + std::to_string(a.modFiles.size()) + " msg=" + r.result.message;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: %s <testsuite dir>\n", argv[0]);
        return 2;
    }
    const std::string dir = argv[1];
    const sm::SaveIdentity identity{.maker = "01", .game = "GZ2E", .saveName = "gczelda2"};
    {
        auto r = sm::read_artifact(dir + "/save.gci");
        const auto& h = r.value.header;
        report("gci_header",
               r && r.value.kind == sm::ArtifactKind::Gci && h.game == "GZ2E" && h.maker == "01" &&
                   h.saveName == "gczelda2" && h.modifiedTime == 0x12345678u && h.blockCount == 1 &&
                   r.value.gci.size() == 0x40 + 0x2000 && r.value.gci[0x41] == 7 &&
                   sm::disc_compatibility(h, identity) == sm::DiscCompatibility::Exact,
               describe(r));
    }
    {
        auto r = sm::read_artifact(dir + "/plain.dusksave");
        report("dusksave_plain",
               r && r.value.kind == sm::ArtifactKind::DuskSave && r.value.header.saveName == "gczelda2" &&
                   r.value.gci.size() == 0x40 + 0x2000 && r.value.modFiles.empty() &&
                   r.value.declaredMods.empty(),
               describe(r));
    }
    {
        auto r = sm::read_artifact(dir + "/with_mod.dusksave");
        const auto it = r.value.modFiles.find("dev.fuzz.mod");
        report("dusksave_mod_sidecar",
               r && r.value.kind == sm::ArtifactKind::DuskSave && r.value.declaredMods.size() == 1 &&
                   r.value.declaredMods[0].id == "dev.fuzz.mod" &&
                   r.value.declaredMods[0].version == "2.0" && it != r.value.modFiles.end() &&
                   std::string(it->second.begin(), it->second.end()) == "{\"coins\": 42}",
               describe(r));
    }
    {
        auto r = sm::read_artifact(dir + "/bad_version.dusksave");
        report("dusksave_bad_version_rejected",
               !r && r.result.message == "The Dusklight save uses an unsupported format version.",
               describe(r));
    }
    {
        sm::GciHeader h{.maker = "01", .game = "RZDE"};
        report("disc_compat_platform",
               sm::disc_compatibility(h, identity) == sm::DiscCompatibility::PlatformChange &&
                   sm::disc_compatibility({.maker = "01", .game = "GZ2P"}, identity) ==
                       sm::DiscCompatibility::RegionChange,
               "compat mismatch");
    }
    return g_failed ? 1 : 0;
}
