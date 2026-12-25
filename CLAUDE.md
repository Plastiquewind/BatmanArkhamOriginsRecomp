# Batman: Arkham Origins Android port: notes for agents

A native Android ARM64 port of Batman: Arkham Origins (Steam PC build, app id 209000): the 32-bit x86
`BatmanOrigins.exe` and the DLLs it loads are statically recompiled to C, compiled for ARM64 with the Win32 /
Direct3D 9 host, and rendered through DXVK (on Turnip or the device's Vulkan driver) or OpenGL ES. The port is in
its early stage. The architecture and pitfalls shared by every port are in
[android-port-devkit](https://github.com/Plastiquewind/android-port-devkit): read its `docs/ARCHITECTURE.md` and
`docs/PITFALLS.md` from a clone next to this repository (`../android-port-devkit/docs/`), or on GitHub where there is
none. The Arkham City port (`../ArkhamCityRecomp`) runs on the same engine generation and is the closest reference.

## Layout

`android/game` is the game layer (`port_game.h`, `game.c`, `steam.c`, stubs, `build.json`), `android/steam` the
Steam emulation sources, `android/app` the game's Java, `android/port.json` the launcher spec, `config/` the pinned
inputs (`modules.json`), `tools/` this game's tools (`make_origins_catalog.py`, `lift_origins.py`, `gen_steam.py`,
`port_steam.py`, `check_toolchain.py`). `ext/` holds the shared repositories as git submodules (clone with
`--recursive`), each with its own `CLAUDE.md`:

| Folder | Repository |
| --- | --- |
| `ext/android-win32-d3d9-host` | Plastiquewind/android-win32-d3d9-host |
| `ext/android-port-native-libs` | Plastiquewind/android-port-native-libs |
| `ext/x86-recomp-lifter` | Plastiquewind/x86-recomp-lifter |
| `ext/android-port-launcher` | Plastiquewind/android-port-launcher |
| `ext/android-port-app` | Plastiquewind/android-port-app |
| `ext/android-port-build` | Plastiquewind/android-port-build |

The android-port-devkit plugin has procedures for this work (`analyze-and-lift`, `device-loop`, `triage-crash`,
`relift-function`, `implement-win32-api`, `perf-profile`, `release`, `try-changes`).
`.claude/settings.json` enables it for this repository, so Claude Code offers to install it on the first session
here; by hand it is `/plugin marketplace add Plastiquewind/android-port-devkit` and
`/plugin install android-port-devkit@android-port-devkit`.

At the start of port work, load the devkit's `orchestrate` skill and follow it: it says which model each phase
needs (Opus for a first lift and first device run and for crashes the usual causes do not explain, Sonnet for routine
work) and which of the plugin's subagents (`port-scout`, `device-runner`, `port-builder`, `perf-runner`,
`crash-analyst`, `change-reviewer`) takes which piece. A skill cannot change the session's own model: when the phase
needs a stronger one, say so and let the user switch.

## Build

```powershell
python tools/make_origins_catalog.py [--module origins|msvcr100|msvcp100]
python tools/lift_origins.py [--module origins]
python tools/gen_steam.py; python tools/port_steam.py        # after a Steam emulation change: android/game/steam.c
python ext/android-port-build/tools/make_pe_tables.py         # after any lift
python ext/android-port-native-libs/tools/fetch_panvk.py      # once: the PanVK driver for Mali GPUs
python ext/android-port-build/tools/build_apk.py              # build/apk/arkhamorigins.apk
```

A full build takes a while; run long builds in the background. The analysis inputs, `game_pc/` (the player's own
unwrapped executable) and `generated/` come from the user's own game files; they never go into git.

## Device

Package `com.arkhamoriginsrecomp.port`; userdata in
`/sdcard/Android/data/com.arkhamoriginsrecomp.port/files/userdata` (log `arkhamorigins.log`, crash journal
`arkhamorigins-crash.txt`, logcat tag `Origins`); game data in `/sdcard/ArkhamOrigins/game`. Follow the devkit's
`device-loop` skill:

- `adb shell df -h /data` before every install; stop when space is short.
- `adb install -r --no-incremental build/apk/arkhamorigins.apk`. Never uninstall and never lower the versionCode:
  both delete the player's saves and configuration.
- Do not delete or change anything on the device beyond the install without asking, and remove diagnosis files you
  leave in userdata.

## Rules

- **Names are the user's call.** Ask before naming a new repository, package, tag or release, and before creating or
  publishing anything on GitHub. Commit locally; push only when asked.
- **New features are planned first.** Before building something new, or changing how something looks or behaves for
  players, show a short plan and, for anything visible, a mockup, and wait for the user's approval of both: no branch
  and no code before it, also when a ticket describes the feature. Bug fixes, routine work and changes the user has
  already spelled out go ahead. The devkit's `plan-feature` skill has the procedure.
- **Shared repositories stay game-neutral.** Code, comments, tests and docs under `ext/` must not name this game or
  any other port, except the existing credits in READMEs and `THIRD_PARTY_NOTICES.md`. Code about this game goes into
  `android/game`, `android/steam`, `android/app` or `tools/` here.
- **Submodule workflow.** `ext/<name>/` is a checkout of its repository. A change to shared code is committed inside
  it (`git -C ext/<name> switch main` first; a submodule starts on a detached HEAD), then the new pin is committed
  here on its own. Pushing the shared repository is the user's decision and comes before pushing a pin that names it.
  Move a pin to the latest main with `git submodule update --remote ext/<name>` and commit it.
- **Shared changes reach the other ports.** A change under `ext/` is picked up by every other port when it moves its
  pin. A new port needs many host shims, and each one changes what the other games get from that API. Before
  changing shared code for this game, prefer a game-layer hook or setting here; if the shared code must change,
  follow the "Existing ports run on this code" rule in that repository's `CLAUDE.md` (current behaviour stays the
  default, nothing the other ports use is renamed or removed, the change is checked in the other ports).
- **Moving a pin can change this game.** Other ports change the shared repositories too. After moving a pin, read the
  shared repository's log since the old pin, build, and run the game before committing the new pin.
- **`generated/` is output.** Fix the lifter, the inputs or the game layer, then lift again; never edit lifted C.
- **No game content in git**: no executables, DLLs, assets, analysis output or lifted C, and no keys (`keys/`,
  `local.json`).
- Documentation in plain English prose.

## Arkham Origins specifics

- **The Steam executable is SteamStub-wrapped.** The lift reads the player's own unwrapped copy under `game_pc/`.
- **There is no Steam on the device.** `steam.c` is generated: `gen_steam.py` builds the interfaces from the SDK
  headers (`STEAM_HEADERS`), `port_steam.py` puts them on the host's shims with the answers in
  `android/steam/steam_answers.c`.
