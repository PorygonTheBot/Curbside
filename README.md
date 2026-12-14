# Curbside / Hudson Run

New York and Jersey City, 1999. An open-world freestyle game: walk, ride BMX,
skate, drive and ride motorcycles through Midtown, downtown and the Jersey docks.
C++17 and OpenGL 3.3, native on Windows (Win32/WGL), Linux (X11/GLX)
and macOS (Cocoa/NSOpenGL).
Everything visible and audible is generated in code.

## Build on Windows

Requirements: Visual Studio 2022 or its Build Tools, with the "Desktop
development with C++" workload (includes MSVC and CMake).

```bat
build             :: release build -> Curbside.exe and CurbsideCLI.exe
build test        :: 261 headless checks
build smoke       :: GPU integration check
build run         :: build, then start the game
build debug       :: unoptimised build -> build\windows-debug\
build clean
```

`build.bat` finds Visual Studio with `vswhere`, so it works from a plain
command prompt. In VS Code, `Ctrl+Shift+B` runs it. `Curbside.exe` has no
console window; `CurbsideCLI.exe` is the same program with a console, for
`--test` and `--smoke`. Both link the C++ runtime statically, so either runs on
a machine without the VC++ redistributable. Audio uses `waveOut` (winmm).

## Build on Linux

Requirements (Ubuntu / WSL): `g++` (C++17), `make`, `libx11-dev`, `libgl-dev`.
PulseAudio is optional at runtime.

```sh
make -j          # release build -> ./Curbside
make debug       # -O0 -g build  -> build/debug/Curbside
make clean
```

The VS Code "Build (WSL)" task runs `make` inside WSL.

## Build on macOS

Requirements: Xcode command line tools (`xcode-select --install`) and CMake
(`brew install cmake`). The release build is a universal binary (Apple
silicon + Intel), minimum macOS 11.

```sh
./build.sh test       # builds Curbside.app + CurbsideCLI, runs the checks
./build.sh smoke      # GPU integration check
./build.sh run        # builds, then launches the game
./build.sh debug      # unoptimised build -> build/macos-debug/
./build.sh clean
```

`build.sh` mirrors Windows' `build.bat`: CMake into `build/macos/`, the
`Curbside.app` bundle plus a `CurbsideCLI` twin in the repository root.
Audio uses CoreAudio (default output unit), window/input are Cocoa/NSOpenGL.
CI builds the bundle on a macOS runner and attaches the zip to the release;
the binary is ad-hoc signed, so the first launch needs right-click > Open
(Gatekeeper). Notarization would need a paid Apple Developer account.

## Run and test (Linux)

```sh
./Curbside            # play
make test             # ./Curbside --test : 261 headless checks
make smoke            # ./Curbside --smoke: GPU integration check, needs a display
make launch           # ./Curbside --launch-check: window + event loop only, needs a display
tools/check_headers.sh  # every header compiles on its own
```

Under WSL2 (WSLg), Mesa may fall back to the slow software renderer
(`llvmpipe`). To use the GPU:

```sh
GALLIUM_DRIVER=d3d12 ./Curbside
```

On a persistent stall the game exits and writes an incident record to
`curbside.log`.

## Controls

| Action | Keys |
| --- | --- |
| Start (Times Square) | Enter |
| Walk / BMX / skate | 1 / 2 / 3 |
| Grab nearby motorcycle | 4 |
| Take or exit the nearest ride | G |
| Move / steer | WASD or arrows |
| Boost, sprint, honk | Shift |
| Jump / handbrake (car) | Space |
| Spin / flip / barspin or kickflip (in the air) | Q, E / F, B / X |
| Grind | Land parallel to a rail; jump again to exit |
| Motorcycle wheelie / stoppie / tuck | Hold Space / X / Shift (release to land and bank points) |
| Punch / kick / guard (on foot) | J / K / L (hold L + A/D to circle a rival) |
| Arcade 9MM on foot | 5 toggles; A/D aim, J or left click fires |
| Stylised blood effects | F8 |
| Bail / replay | T / Z |
| Look behind | Hold V |
| Orbit camera / cycle cameras | O / C |
| Street camera tilt / skyline view | U / Y (A/D rotate, W/S altitude; simulation pauses) |
| District directory | I (arrows choose, Enter travels; stops 19 and 20 are the original square and the Jersey docks) |
| Respawn / pause / toggle on-screen controls | R / Esc / H |
| LAN multiplayer (garage) | F9 — host or join a game on your network; see [docs/multiplayer.md](docs/multiplayer.md) |
| Quit from anywhere | F10 |

Free roam, alone or with up to 8 players on a LAN ([docs/multiplayer.md](docs/multiplayer.md)).
Replays, damage and points last for the current session.

### Casualties and EMS

Pedestrians you shoot, or hit with a car or a fast motorcycle, are seriously
injured: they stay down instead of getting back up. A fleet of four ambulances
answers them. Each ambulance carries two patients, and a two-person crew
stretchers each one aboard before driving off to the nearest hospital (Bellevue,
St Clare's, Roosevelt or Jersey City Medical Center). The ambulance then comes
back for anyone still down. While shots have been fired nearby in the last few
seconds, crews wait at least 50 m away and move in once it is quiet. A casualty
who drops out of view despawns instead of waiting for a pickup. Ambulances
can't be taken.

## Source layout

```
src/
  main.cpp              entry point: game loop, --test, --smoke and --launch-check dispatch
  core/math             vectors, bases, matrices, camera, shared RNG
  platform/             window + GL context (window_win32 / window_x11 /
                        window_cocoa), key mapping, GL loader (glad, Windows only),
                        include wrappers
  audio/                procedural audio: waveOut on Windows, CoreAudio on
                        macOS, PulseAudio (dlopen'd at runtime) on Linux
  render/               mesh building, text, palette, shaders, renderer, street view
  world/                NYC survey decoding (metro), terrain, props, city,
                        Midtown props, landmarks, streamed skyline, makeWorld()
  vehicles/             soft-body lattice and rig, car body meshes
  art/                  skeletons, bicycles/skateboards, motorcycles, characters
  physics/              falling-body broad phase, ragdolls, loose rides
  game/                 pose, stops, replay/records, traffic, street sim, Game
  net/                  LAN multiplayer: wire codec, session logic, UDP sockets
  ui/                   HUD, menus, frame composition
  app/                  fixed-step clock, stall watchdog, GPU frame queue
  tests/                --test simulation checks and --smoke GPU check
  data/nyc_data.cpp     embedded street geometry (see nyc_data.h for sources)
```

Conventions:

- Each module is a `.h` / `.cpp` pair. Headers use `#pragma once`, contain types,
  constants, declarations and small inline helpers, and must compile on their
  own (`tools/check_headers.sh`).
- Function bodies and global objects are defined once in the `.cpp`. Helpers
  used by only one file live in an anonymous namespace there.
- Larger member functions are defined out of line; one-liners stay in the class.
- Module dependencies run one way, roughly in the order listed above.
- Shared constants are C++17 `inline` variables; globals are `extern` in headers.
- `core/math.h` brings `std::abs/min/max/string/vector` into scope because the
  game code is written against those unqualified names.
- Only `platform/x11.h` includes Xlib/GLX headers and only `platform/win32.h`
  includes `<windows.h>` (both define macros that leak into every includer).
  The one exception is `net/udp_win.cpp`, which includes `<winsock2.h>`
  privately; no header pulls it in.
- Windows release builds use `/fp:precise`: the simulation is frame-exact and
  the checks expect the same IEEE results on both platforms.
- Avoid GLSL names that collide with built-ins (`noise1`..`noise4` included);
  Mesa tolerates the overload, Intel and NVIDIA drivers reject it.
- `third_party/glad` is generated (see its README); don't edit by hand.

## Data credits

Street geometry comes from City of New York Open Data (modern survey, period art
direction). Sources and projection details are in `src/data/nyc_data.h`.
