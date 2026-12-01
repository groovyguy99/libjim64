# libjim64

Earthworm Jim from *Earthworm Jim 3D* (N64) as a drop-in library, the way
[libsm64](https://github.com/libsm64/libsm64) packages Mario from *Super Mario 64*.

Everything that makes Jim *Jim* runs from EWJ3D's own recompiled code (from the EarthwormJimRe3D recomp):
movement and physics, the action state machine, jump / head-helicopter / head-whip / blaster, health, lives,
death sequence, animation, his mesh and textures, and his sound effects through the game's own audio engine.
The host game only supplies collision, input, a camera direction, and draws the triangles it gets back.

No game data is in this repo: you load the user's own EWJ3D ROM at runtime (`jim64_global_init`), plus the
8 MB state image `tests/snap_hub.bin` that the library boots from.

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
`build.bat` (clang-cl + Ninja) -> `build/jim64.dll`, `build/jim64.lib`. Tests: `build/api_test.exe <rom> tests/snap_hub.bin`.

## Example host
Example host integration in `src/jim/jim_player.cpp`: J or D-pad Left swaps Banjo for Jim
(`TOOIE_JIM=1` starts with him on). It answers Jim's floor/wall queries with Tooie's collision (func_800C5CC0 /
func_800C6A7C), moves Banjo's body to Jim, draws Jim's mesh into Tooie's display list, mirrors Tooie damage onto Jim
and plays his sound through SDL. See docs/PROGRESS.md for status.

## Not in this repository

This repository holds source only. No game data is included, so you need your own copy of the game:

- The ROM is not included.
- The generated C code is not included. Make it again from your ROM with N64Recomp (from the EarthwormJimRe3D recomp project).
- The 8 MB state image (`tests/snap_hub.bin`) is not included. It is a snapshot of the game's memory, so you need to make your own from your copy of the game.
- Builds and the test dumps (textures, sounds, screenshots) are not included.
