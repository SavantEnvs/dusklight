// Known-answer tests for dusklight's mod package validation (dusk::mods::inspect_mod_bundle),
// built with normal flags by mayhem/build.sh and run by mayhem/test.sh on the committed
// packages in mayhem/fuzz_mod_bundle/testsuite. Prints "PASS <name>" / "FAIL <name>: <why>".
#include <cstdio>
#include <string>

#include "dusk/mod_loader.hpp"
#include "dusk/mods/loader/native_module.hpp"

using dusk::mods::ModMetadata;

static int g_failed = 0;
static void report(const char* name, bool ok, const std::string& why) {
    if (ok) {
        std::printf("PASS %s\n", name);
    } else {
        std::printf("FAIL %s: %s\n", name, why.c_str());
        g_failed++;
    }
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: %s <testsuite dir>\n", argv[0]);
        return 2;
    }
    const std::string dir = argv[1];
    {
        ModMetadata m; std::string err; bool native = true;
        bool ok = dusk::mods::inspect_mod_bundle(dir + "/template_mod.dusk", m, err, &native);
        report("template_mod_metadata",
               ok && m.id == "com.example.mod" && m.name == "Template Mod" && m.version == "1.0.0"
                   && m.author == "You" && m.description == "An example Dusklight mod"
                   && m.iconPath.empty() && !native && err.empty(),
               "ok=" + std::to_string(ok) + " id=" + m.id + " err=" + err);
    }
    {
        ModMetadata m; std::string err; bool native = false;
        bool ok = dusk::mods::inspect_mod_bundle(dir + "/full_mod.dusk", m, err, &native);
        report("full_mod_icon_and_native",
               ok && m.id == "dev.fuzz.full_mod" && m.version == "1.2.3" && m.iconPath == "res/i.png"
                   && m.bannerPath.empty() && native,
               "ok=" + std::to_string(ok) + " icon=" + m.iconPath + " banner=" + m.bannerPath
                   + " native=" + std::to_string(native) + " err=" + err);
    }
    {
        ModMetadata m; std::string err;
        bool ok = dusk::mods::inspect_mod_bundle(dir + "/bad_id.dusk", m, err, nullptr);
        report("bad_id_rejected", !ok && err.find("Invalid mod ID") != std::string::npos,
               "ok=" + std::to_string(ok) + " err=" + err);
    }
    {
        ModMetadata m; std::string err;
        bool ok = dusk::mods::inspect_mod_bundle(dir + "/does_not_exist.dusk", m, err, nullptr);
        report("missing_file_rejected", !ok && !err.empty(), "ok=" + std::to_string(ok));
    }
    return g_failed ? 1 : 0;
}
