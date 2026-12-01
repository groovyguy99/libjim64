# libjim64

Earthworm Jim from *Earthworm Jim 3D* (N64) as a drop-in library, the way
[libsm64](https://github.com/libsm64/libsm64) packages Mario from *Super Mario 64*.

Everything that makes Jim *Jim* runs from EWJ3D's own recompiled code (N64Recomp of your ROM):
movement and physics, the action state machine, jump / head-helicopter / head-whip / blaster, health, lives,
death sequence, animation, his mesh and textures, and his sound effects through the game's own audio engine.
The host game only supplies collision, input, a camera direction, and draws the triangles it gets back.

No game data is in this repo: you load the user's own EWJ3D ROM at runtime (`jim64_global_init`), plus the
8 MB state image `jim64-state.bin` that setup makes from the same ROM.

## Download (no build needed)

The [Releases](https://github.com/groovyguy99/libjim64/releases) page has a ready-made Windows x64 build:
`jim64.dll`, `jim64.lib`, `include/libjim64.h` and `jim_statemaker.exe`. All you need with it is your own Earthworm Jim 3D (USA) ROM.

1. Make the state image from your ROM once: `jim_statemaker.exe "Earthworm Jim 3D (USA).z64" jim64-state.bin`. It checks that the ROM is the
   unmodified US release (any byte order) and boots it to make the image.
2. Link `jim64.lib` (or load `jim64.dll`) in your game, include `libjim64.h` and pass the ROM and `jim64-state.bin` to `jim64_global_init`.

No compiler, Python or Visual C++ redistributable is needed. To build it yourself instead, see Build below.

## API (include/libjim64.h)
| libsm64 | libjim64 |
|---|---|
| `sm64_global_init(rom, texture_out)` | `jim64_global_init(rom, size, state_image, size, texture_out, debug_print)` |
| `sm64_static_surfaces_load` | `jim64_set_collision(&Jim64Collision{find_floor, resolve_walls, find_ceiling, find_water}, user)` |
| `sm64_mario_create(x,y,z)` | `jim64_jim_create(x,y,z)` |
| `sm64_mario_tick(id, inputs, state, geometry)` | `jim64_jim_tick(id, &Jim64Inputs, &Jim64State, &Jim64GeometryBuffers, &Jim64SoundEvents)` (30 Hz) |
| `sm64_set_mario_*` | `jim64_set_position/angle/velocity/health/lives/weapon/invincibility`, `jim64_heal`, `jim64_take_damage`, `jim64_kill` |
| `sm64_audio_tick` | `jim64_audio_tick(queued, desired, out)` - 44100 Hz stereo |
| texture atlas | 1024x1024 RGBA atlas + `jim64_texture_count/info` for native N64-style texture pages |

Buttons use the N64 layout: A jump (tap again in the air: head helicopter), B head whip, Z fire gun, L/R.
Jim is about 8 units tall.

## Build

Windows, with Python 3, git, and Visual Studio 2022 or newer ("Desktop development with C++" plus "C++ Clang tools").

1. `python tools/setup.py "path/to/Earthworm Jim 3D (USA).z64"` (once, any byte order). It checks the ROM, builds
   N64Recomp, makes the recompiled code in `gen/`, runs `build.bat`, and then makes `jim64-state.bin`: the state
   maker (`build/jim_statemaker.exe`) boots the game from the ROM with no window or sound, presses through the
   title and opening comic into the hub, and saves the game's memory once Jim is under player control (about
   a minute).
2. After that, `build.bat` rebuilds the library (`build/jim64.dll`, `build/jim64.lib`) and tests.
3. Check it: `build/api_test.exe recomp/ewj3d.us.z64 jim64-state.bin` should end with `0 failures`.

## Example host
Example host integration in `src/jim/jim_player.cpp`: J or D-pad Left swaps Banjo for Jim
(`TOOIE_JIM=1` starts with him on). It answers Jim's floor/wall queries with Tooie's collision (func_800C5CC0 /
func_800C6A7C), moves Banjo's body to Jim, draws Jim's mesh into Tooie's display list, mirrors Tooie damage onto Jim
and plays his sound through SDL. See docs/PROGRESS.md for status.

## Not in this repository

This repository holds source only. No game data is included, so you need your own copy of the game:

- The ROM is not included.
- The generated C code and the state image are not included. `tools/setup.py` makes both from your ROM.
- Builds and the test dumps (textures, sounds, screenshots) are not included.
