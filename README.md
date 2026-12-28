# hypr-access

Compositor-level accessibility for [Hyprland](https://hypr.land) — as
Hyprland plugins.

Hyprland has no compositor-level accessibility layer: a screen reader
such as Orca runs as an ordinary session process and can only see what
applications expose over AT-SPI. The compositor's own surfaces and
state — which window just took focus, which workspace you landed on,
the window switcher, the lock screen — are invisible to it. (GNOME's
Mutter implements an `org.freedesktop.a11y.Manager` session service
for exactly this; Hyprland has no equivalent.)

hypr-access closes that gap from inside the compositor, one plugin at
a time. It is built for [Access OS](https://github.com/Boo15mario)'s
WM edition, which runs Hyprland, but the plugins work on any Hyprland
of the targeted version.

**Target: Hyprland 0.57.2** (plugin API version `0.2`). Hyprland
plugins are ABI-tied to the exact Hyprland build they were compiled
against — the loader checks a hash composed from the Hyprland commit
and its aquamarine / hyprutils / hyprgraphics / hyprcursor / hyprlang
versions — so a `.so` built against other headers will be rejected.
Always build against the headers of the Hyprland you will load into.

## Plugins

### hypr-access-announcer (v0.1.0)

Speaks window-focus changes and workspace switches through
speech-dispatcher. This is the MVP: the two announcements a blind user
needs most when driving a tiling compositor blind, delivered by the
compositor itself rather than guessed from outside.

Speech goes through speech-dispatcher, never a bundled synthesizer:

- `libspeechd` backend — one persistent connection, used when the
  plugin is built with libspeechd support (CMake detects it).
- `spd-say` backend — spawns the `spd-say` binary; no link-time
  dependency, works anywhere speech-dispatcher runs.

Configuration (all values live under the `plugin:` namespace; the
names below are the source of truth):

| Value | Type | Default | Meaning |
|---|---|---|---|
| `plugin:hypr-access-announcer:enabled` | bool | `true` | Master switch for all announcements |
| `plugin:hypr-access-announcer:announce_focus` | bool | `true` | Announce window focus changes |
| `plugin:hypr-access-announcer:announce_workspace` | bool | `true` | Announce workspace switches |
| `plugin:hypr-access-announcer:mode` | string | `speech` | `speech`, `log` (write announcements to the Hyprland log at debug level instead of speaking — for testing; run with debug logging on to see them), or `off` |
| `plugin:hypr-access-announcer:backend` | string | `libspeechd` if built in, else `spd-say` | Which speech path to use |
| `plugin:hypr-access-announcer:focus_format` | string | `{app}: {title}` | Focus announcement format; placeholders `{app}`, `{title}` |
| `plugin:hypr-access-announcer:workspace_format` | string | `Workspace {name}` | Workspace announcement format; placeholders `{name}`, `{id}` |
| `plugin:hypr-access-announcer:spd_say_path` | string | `spd-say` | spd-say binary (PATH name or absolute path) |

Behaviour notes:

- When focus goes to no window (last window closed, empty workspace),
  the announcement uses `Desktop` as the app name.
- The same announcement is never spoken twice in a row — focus and
  workspace events often fire together for one user action.
- Window titles are sanitized (control characters stripped) before
  they reach the synthesizer.

## Building

With CMake, against an installed Hyprland's headers (the `hyprland`
pkg-config package):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
# produces build/hypr-access-announcer.so
```

With Nix, the flake builds the plugin against the exact Hyprland
0.57.2 of Access OS's Nix stack (nixpkgs
`08188e72276848880a783b2a36619fe3766f3173`, whose `hyprland` is the
0.57.2 build Access OS ships):

```sh
nix build .#hypr-access-announcer
```

## Installing

With hyprpm (this repo carries a `hyprload.toml`):

```sh
hyprpm add https://github.com/Boo15mario/hypr-access
hyprpm enable hypr-access-announcer
```

Or by hand:

```sh
hyprctl plugin load /path/to/hypr-access-announcer.so
```

Within Access OS, plugins are distributed as git repos and installed
from Boo15mario's own repos of record; this repo is the home of the
Hyprland-native accessibility plugins, and Access OS's WM edition
will consume it from there (packaging into COPR/OBS/Nix follows the
same pattern as the rest of the Access OS stack).

## Roadmap

Honest status: only the announcer exists today. The rest is planned,
not built:

- **Window-switcher and overview announcements** — speak switcher
  movement and selection the way the announcer speaks focus.
- **An AT-SPI-facing event bridge** — publish compositor state
  (focused window, workspace, switcher) in a form assistive
  technology can consume, moving toward an
  `org.freedesktop.a11y.Manager`-style service for Hyprland.
- **Lock-screen state announcements** — "session locked / unlocked"
  from the compositor side, including the crashed-lockscreen fallback
  state that is currently silent to Orca.

## License

BSD 3-Clause — see [LICENSE](LICENSE). Same license as Hyprland
itself.
