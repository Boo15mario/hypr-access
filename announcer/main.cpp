// hypr-access-announcer
//
// Speaks window-focus changes and workspace switches through
// speech-dispatcher, from inside Hyprland. Part of hypr-access:
// compositor-level accessibility for Hyprland.
//
// Targets Hyprland 0.57.2 (plugin API version "0.2"). Hyprland plugins
// are ABI-tied to the exact Hyprland build they were compiled against;
// always build against the headers of the Hyprland you will load into.

#include <src/plugins/PluginAPI.hpp>

#include <src/event/EventBus.hpp>
#include <src/desktop/view/window/Window.hpp>
#include <src/workspace/HLWorkspace.hpp>
#include <src/config/values/types/BoolValue.hpp>
#include <src/config/values/types/StringValue.hpp>
#include <src/debug/log/Logger.hpp>

#include <string>

#include "speech.hpp"

// ---------------------------------------------------------------- config

static HANDLE g_handle = nullptr;

static SP<Config::Values::CBoolValue>   g_cfgEnabled;
static SP<Config::Values::CBoolValue>   g_cfgAnnounceFocus;
static SP<Config::Values::CBoolValue>   g_cfgAnnounceWorkspace;
static SP<Config::Values::CStringValue> g_cfgMode;            // speech | log | off
static SP<Config::Values::CStringValue> g_cfgBackend;         // libspeechd | spd-say
static SP<Config::Values::CStringValue> g_cfgFocusFormat;     // {app} {title}
static SP<Config::Values::CStringValue> g_cfgWorkspaceFormat; // {name} {id}
static SP<Config::Values::CStringValue> g_cfgSpdSayPath;

static CHyprSignalListener g_focusListener;
static CHyprSignalListener g_workspaceListener;

static std::string g_lastAnnouncement;

// ---------------------------------------------------------------- helpers

// Window titles and app ids are compositor-external strings: strip
// control characters so nothing weird reaches the speech synthesizer
// or the log.
static std::string sanitize(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (const char c : in) {
        const auto uc = static_cast<unsigned char>(c);
        out += (uc < 0x20 || uc == 0x7f) ? ' ' : c;
    }
    return out;
}

// Collapse runs of whitespace, trim the ends, and drop a dangling
// separator left behind by an empty substitution (e.g. "{app}: {title}"
// with no title becomes "app", not "app:").
static std::string tidy(const std::string& in) {
    std::string out;
    bool        pendingSpace = false;
    for (const char c : in) {
        if (c == ' ' || c == '\t') {
            pendingSpace = !out.empty();
            continue;
        }
        if (pendingSpace)
            out += ' ';
        pendingSpace = false;
        out += c;
    }
    while (!out.empty() && (out.back() == ':' || out.back() == ',' || out.back() == '-'))
        out.pop_back();
    while (!out.empty() && out.back() == ' ')
        out.pop_back();
    return out;
}

static std::string replaceAll(std::string str, const std::string& from, const std::string& to) {
    if (from.empty())
        return str;
    std::string::size_type pos = 0;
    while ((pos = str.find(from, pos)) != std::string::npos) {
        str.replace(pos, from.size(), to);
        pos += to.size();
    }
    return str;
}

// ---------------------------------------------------------------- announce

static void announce(const std::string& raw) {
    if (!g_cfgEnabled->value())
        return;

    const std::string text = tidy(sanitize(raw));
    if (text.empty())
        return;

    // Focus and workspace events can both fire for one user action, and
    // compositors re-emit focus on transient changes. Never say the
    // exact same thing twice in a row.
    if (text == g_lastAnnouncement)
        return;
    g_lastAnnouncement = text;

    const std::string mode = g_cfgMode->value();
    if (mode == "off")
        return;
    if (mode == "log") {
        Log::logger->log(Hyprutils::CLI::LOG_DEBUG, "[hypr-access-announcer] would say: " + text);
        return;
    }
    Speech::speak(text, g_cfgBackend->value(), g_cfgSpdSayPath->value());
}

// ---------------------------------------------------------------- events

static void onActiveWindow(const PHLWINDOW& window, Desktop::eFocusReason) {
    if (!g_cfgAnnounceFocus->value())
        return;

    std::string app, title;
    if (window) {
        app   = window->metadata().appID();
        title = window->metadata().title();
    } else {
        // Focus went to no window (last window on the workspace closed,
        // or an empty workspace was switched to).
        app = "Desktop";
    }

    std::string out = g_cfgFocusFormat->value();
    out             = replaceAll(out, "{app}", app);
    out             = replaceAll(out, "{title}", title);
    announce(out);
}

static void onActiveWorkspace(const PHLWORKSPACE& workspace) {
    if (!g_cfgAnnounceWorkspace->value() || !workspace)
        return;

    std::string id;
    if (const auto numbered = workspace->numberedID(); numbered.has_value())
        id = std::to_string(numbered.value());

    std::string name = workspace->displayName();
    if (name.empty())
        name = id.empty() ? "special" : id;

    std::string out = g_cfgWorkspaceFormat->value();
    out             = replaceAll(out, "{name}", name);
    out             = replaceAll(out, "{id}", id);
    announce(out);
}

// ---------------------------------------------------------------- plugin entry points

APICALL EXPORT std::string PLUGIN_API_VERSION() {
    return HYPRLAND_API_VERSION;
}

APICALL EXPORT PLUGIN_DESCRIPTION_INFO PLUGIN_INIT(HANDLE handle) {
    g_handle = handle;

    g_cfgEnabled = makeShared<Config::Values::CBoolValue>("plugin:hypr-access-announcer:enabled", "Enable or disable all hypr-access-announcer announcements", true);
    g_cfgAnnounceFocus =
        makeShared<Config::Values::CBoolValue>("plugin:hypr-access-announcer:announce_focus", "Announce window focus changes", true);
    g_cfgAnnounceWorkspace =
        makeShared<Config::Values::CBoolValue>("plugin:hypr-access-announcer:announce_workspace", "Announce workspace switches", true);
    g_cfgMode = makeShared<Config::Values::CStringValue>("plugin:hypr-access-announcer:mode",
                                                         "Announcement mode: speech (speak via speech-dispatcher), log (write to the Hyprland log only), off (stay silent)",
                                                         "speech");
    g_cfgBackend = makeShared<Config::Values::CStringValue>(
        "plugin:hypr-access-announcer:backend", "Speech backend: libspeechd (needs a build with libspeechd support) or spd-say (spawn the spd-say binary)",
#ifdef HYPR_ACCESS_HAVE_LIBSPEECHD
        "libspeechd"
#else
        "spd-say"
#endif
    );
    g_cfgFocusFormat = makeShared<Config::Values::CStringValue>("plugin:hypr-access-announcer:focus_format",
                                                                "Spoken format for focus changes. Placeholders: {app}, {title}", "{app}: {title}");
    g_cfgWorkspaceFormat = makeShared<Config::Values::CStringValue>("plugin:hypr-access-announcer:workspace_format",
                                                                    "Spoken format for workspace switches. Placeholders: {name}, {id}", "Workspace {name}");
    g_cfgSpdSayPath      = makeShared<Config::Values::CStringValue>("plugin:hypr-access-announcer:spd_say_path",
                                                                    "spd-say binary to spawn when backend is spd-say (name on PATH or absolute path)", "spd-say");

    HyprlandAPI::addConfigValueV2(handle, g_cfgEnabled);
    HyprlandAPI::addConfigValueV2(handle, g_cfgAnnounceFocus);
    HyprlandAPI::addConfigValueV2(handle, g_cfgAnnounceWorkspace);
    HyprlandAPI::addConfigValueV2(handle, g_cfgMode);
    HyprlandAPI::addConfigValueV2(handle, g_cfgBackend);
    HyprlandAPI::addConfigValueV2(handle, g_cfgFocusFormat);
    HyprlandAPI::addConfigValueV2(handle, g_cfgWorkspaceFormat);
    HyprlandAPI::addConfigValueV2(handle, g_cfgSpdSayPath);

    g_focusListener     = Event::bus()->m_events.window.active.listen(&onActiveWindow);
    g_workspaceListener = Event::bus()->m_events.workspace.active.listen(&onActiveWorkspace);

    return {"hypr-access-announcer", "Speaks window focus changes and workspace switches through speech-dispatcher", "Boo15mario", "0.1.0"};
}

APICALL EXPORT void PLUGIN_EXIT() {
    g_focusListener.reset();
    g_workspaceListener.reset();
    Speech::shutdown();
}
