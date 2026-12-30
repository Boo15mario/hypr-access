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

The build also builds the verification tools in `tests/` — a loader
harness that replicates the checks Hyprland's plugin loader performs
before `pluginInit`, and a probe that recomposes the loader's client
hash from the build headers — and runs them under CTest:

```sh
ctest --test-dir build --output-on-failure
```

(Pass `-DBUILD_TESTING=OFF` to configure without them.)

With Nix, the flake builds the plugin against the exact Hyprland
0.57.2 of Access OS's Nix stack (nixpkgs
`08188e72276848880a783b2a36619fe3766f3173`, whose `hyprland` is the
0.57.2 build Access OS ships):

```sh
nix build .#hypr-access-announcer
```

## Installing

### Access OS (packaged — the primary route)

Access OS ships the announcer prebuilt through Boo15mario's own
repos, built against the exact Hyprland 0.57.2 its images run. That
matters more than convenience: a `.so` built against any other
headers is rejected by the loader's hash check, and the WM images
carry no toolchain for building one in place.

- **Tumbleweed** — OBS project `home:Boo15mario:AccessOS`
  (packaging sources: Boo15mario/access-os-obs):

  ```sh
  sudo zypper install hypr-access-announcer
  ```

- **Fedora** — COPR `boo15mario/access-os`
  (packaging sources: Boo15mario/access-copr):

  ```sh
  sudo dnf install hypr-access-announcer
  ```

- **Nix** — the `hypr-access-announcer` package in
  Boo15mario/Access-nix, built with `mkHyprlandPlugin` against the
  pinned nixpkgs Hyprland; the flake in this repo builds the same
  package standalone (`nix build .#hypr-access-announcer`).

The distro packages install the plugin as
`/usr/lib64/hypr-access/hypr-access-announcer.so`; load it with:

```sh
hyprctl plugin load /usr/lib64/hypr-access/hypr-access-announcer.so
```

### hyprpm (upstream-style, where a toolchain exists)

On a Hyprland install that has git, a compiler, CMake and the
Hyprland headers available, hyprpm can build and load the plugin the
usual way (this repo carries a `hyprload.toml`):

```sh
hyprpm add https://github.com/Boo15mario/hypr-access
hyprpm enable hypr-access-announcer
```

This route cannot work on a stock Access OS WM image: the image
ships hyprpm but none of its prerequisites — no git, compiler, CMake
or headers, and no room in the overlay to add them — which is
exactly why the packaged route above is the primary one there.

### By hand

```sh
hyprctl plugin load /path/to/hypr-access-announcer.so
```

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
