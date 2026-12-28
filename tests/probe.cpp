// Verification probe (not part of the plugin): recomposes the client
// hash exactly the way PluginAPI.hpp's __hyprland_api_get_client_hash()
// does — same std::format expression, same stripPatch rule — but only
// from <src/version.h>, so it links standalone. The macros come from
// the version.h of the Hyprland build the plugin targets; Hyprland
// composes the identical string server-side from the same header, so
// a match proves the plugin was built against the right headers.
#include <src/version.h>

#include <cstdio>
#include <format>
#include <string>
#include <string_view>

int main() {
    static auto stripPatch = [](const char* ver) -> std::string {
        std::string_view v = ver;
        if (!v.contains('.'))
            return std::string{v};

        return std::string{v.substr(0, v.find_last_of('.'))};
    };

    const std::string ver = std::format("{}_aq_{}_hu_{}_hg_{}_hc_{}_hlg_{}", GIT_COMMIT_HASH, stripPatch(AQUAMARINE_VERSION), stripPatch(HYPRUTILS_VERSION),
                                        stripPatch(HYPRGRAPHICS_VERSION), stripPatch(HYPRCURSOR_VERSION), stripPatch(HYPRLANG_VERSION));
    std::printf("%s\n", ver.c_str());
    return 0;
}
