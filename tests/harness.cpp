// Verification harness (not part of the plugin): replicates the
// checks Hyprland 0.57.2's CPluginSystem::loadPluginInternal performs
// before calling pluginInit:
//   1. dlopen(path, RTLD_LAZY) succeeds
//   2. dlsym("pluginAPIVersion") and dlsym("pluginInit") resolve
//   3. pluginAPIVersion() == HYPRLAND_API_VERSION ("0.2")
// pluginInit itself is NOT called (it needs a live compositor).
//
// Note: a Hyprland plugin's undefined compositor symbols (Event::bus,
// the config value classes, HyprlandAPI functions, ...) are provided
// by the compositor process at load time, so outside a live Hyprland
// session dlopen needs those symbols supplied some other way (e.g. a
// stub .so defining them, LD_PRELOADed — they are never called here,
// only pluginAPIVersion is).
#include <dlfcn.h>

#include <cstdio>
#include <string>
#include <unistd.h>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <plugin.so>\n", argv[0]);
        return 2;
    }

    void* mod = dlopen(argv[1], RTLD_LAZY | RTLD_GLOBAL);
    if (!mod) {
        std::printf("FAIL dlopen: %s\n", dlerror());
        std::fflush(stdout);
        _exit(1);
    }
    std::printf("OK   dlopen (RTLD_LAZY)\n");

    using ApiVerFn = std::string (*)();
    auto apiVer    = reinterpret_cast<ApiVerFn>(dlsym(mod, "pluginAPIVersion"));
    void* init     = dlsym(mod, "pluginInit");
    void* exitFn   = dlsym(mod, "pluginExit");
    std::printf("%s pluginAPIVersion symbol\n", apiVer ? "OK  " : "FAIL");
    std::printf("%s pluginInit symbol\n", init ? "OK  " : "FAIL");
    std::printf("%s pluginExit symbol (optional, used on unload)\n", exitFn ? "OK  " : "MISS");

    if (!apiVer || !init) {
        std::fflush(stdout);
        _exit(1);
    }

    const std::string ver = apiVer();
    std::printf("%s pluginAPIVersion() == \"%s\" (expected \"0.2\")\n", ver == "0.2" ? "OK  " : "FAIL", ver.c_str());

    // _exit, not return: with compositor symbols stubbed (see header
    // note), some plugin globals were never really constructed, and
    // running their destructors via exit handlers would crash. The
    // checks are done by this point.
    std::fflush(stdout);
    _exit(ver == "0.2" ? 0 : 1);
}
