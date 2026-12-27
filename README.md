# Lust

Small external overlay for Roblox (Windows, x64). Dark blue Dear ImGui menu, tabs
**Combat / Visuals / Misc / World / Rage / Settings**. The menu hide/show key and a **Stream proof**
option (hides the overlay from screen capture, Windows 10 2004+) are in **Settings**; default key `Insert`.

## Layout

    src/core      main.cpp (window, D3D11, main loop)
    src/memory    Process: OpenProcess/Read/WriteProcessMemory, module + window lookup
    src/game      Game: instance-tree walk, Snapshot/PlayerInfo
    src/offsets   OffsetTable, offsets.txt parser/loader
    src/features  Settings, Features (aim, ESP support, overrides, movement)
    src/math      Vec2/Vec3, world-to-screen, aim helpers (no Windows dependency)
    src/ui        Ui: menu + overlay drawing
    tests         platform-independent logic tests + reference dump

## Get the exe from GitHub

1. Create a repository and upload everything in this folder (keep `.github/workflows/build.yml`).
2. Push to `main`. Actions (`build`) compiles it on `windows-latest`.
3. Download `Lust.exe` from **Releases -> latest** (rebuilt on every push),
   or from the run's **Artifacts**. You can also start a build by hand: Actions -> build -> Run workflow.

## Run

Run `Lust.exe` at any time. It shows "Waiting for Roblox", checks twice a second, and attaches
once `RobloxPlayerBeta.exe` is running and has a window. It re-attaches by itself if Roblox restarts.
The overlay then follows the game window. Settings -> Status shows what was
validated (DataModel class check, VisualEngine cross-check, view matrix plausibility).

## Offsets

The offsets compiled in come from the `@kqrara` dump you supplied. That dump has **no build/version
header**, so the matching Roblox build is unknown. To avoid running stale offsets:

- Put an `offsets.txt` next to the exe. It overrides any value, same `Class::Field = 0x..` format
  (you can paste a whole new dump; unused entries are ignored).
- Pin the build by adding a line `expected_version = version-xxxxxxxxxxxxxxxx` (the folder name under
  `%LOCALAPPDATA%\Roblox\Versions\`). On a different build the tool refuses to attach.

Offsets used: see `src/offsets/Offsets.hpp` (35 entries). Static pointers are RVAs from the exe image base.

## Build locally

    cmake -S . -B build -A x64
    cmake --build build --config Release
    -> build\Release\Lust.exe

Dependency: Dear ImGui v1.91.9b (fetched by CMake). Needs a C++20 MSVC (Visual Studio 2022).

## Not verified

This was cross-compiled and unit-tested for the pure logic only; it has not been run against a live
Roblox process. Known open points: whether Roblox's anti-tamper lets `OpenProcess` through on your
build, the view-matrix layout (checked for plausibility at runtime, ESP simply stays off if wrong),
aim sensitivity (uncalibrated), box and head offsets (approximate), and the types of the Lighting
fields (assumed float / byte).
