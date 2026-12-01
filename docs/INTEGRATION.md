# Integrating libjim64 into a game

Reference host: the example host source `src/jim/jim_player.cpp` (build glue in `cmake/Jim.cmake`).
It is a complete working example: collision, input, camera, rendering, audio, damage both ways, and enemy hits.

## 1. Files to ship
- `jim64.dll` / `jim64.lib` and `include/libjim64.h`.
- The user's own **Earthworm Jim 3D (USA)** ROM (z64/n64/v64 are all accepted). Never ship the ROM.
- The **state image** (8 MB, see below).

## 2. Startup
```c
uint8_t* atlas = malloc(JIM64_TEXTURE_WIDTH * JIM64_TEXTURE_HEIGHT * 4);
jim64_global_init(rom, rom_size, state, state_size, atlas, my_log);   // 0 = ok
jim64_set_collision(&(Jim64Collision){ my_floor, my_walls, my_ceiling, my_water }, my_world);
int id = jim64_jim_create(x / S, y / S, z / S);                       // S = host units per Jim unit
```

## 3. Units and scale
Jim works in EWJ3D units: Y is up, and he is about 8 units tall with a wall radius of about 4. Choose a scale
`S` so he is the right size in your world. The example host uses S = 16 (Banjo is about 130 Tooie units tall).
Divide positions by S before you pass them in, multiply what comes back by S, and do the same in every
collision callback.

## 4. Collision callbacks (all in Jim units)
- `find_floor(x, y, z)`: the highest floor at or below (x, y, z). libjim64 already adds the 4-unit step
  height. Return -10000 when there is none. Fill the normal, and the surface type (`JIM64_SURFACE_*`) for
  lava, spikes, pits and so on.
- `resolve_walls(pos, radius)`: push the sphere out of walls and return the strongest wall normal.
  The sphere is centred at mid-body (feet + 4), so a lip below that height counts as a step.
  libjim64 also uses `find_floor` just behind each wall to find the wall's top, which drives **ledge grab**.
- `find_ceiling` and `find_water` are optional (they may be NULL).
- The same callbacks also answer EWJ3D's sphere "is this blocked?" test (`func_8002F0E0`). That test is used
  by ledge climbing, standing up and shots.

## 5. Every frame (30 Hz)
```c
Jim64Inputs in = { buttons, stick_x, stick_y /* +y = forward */, cam_fwd_x, cam_fwd_z };
jim64_jim_tick(id, &in, &state, &geo, &snd);
```
- `buttons` uses the N64 layout (`JIM64_BTN_*`). Map C-down too (duck), plus C-up and R (first-person,
  weapon cycling).
- `cam_look_*` is the camera's horizontal forward vector, so the stick is camera-relative.
- `geo` holds world-space triangles (position, normal, colour, uv on the atlas; optional per-tri
  `tex_index` / per-vertex `tex_st` for native N64 texture pages). Scale them by S and draw.
  `JIM64_GEO_MAX_TRIANGLES` is the buffer size.
- `snd` lists the sounds that started this tick (sfx or voice). The audio itself comes from
  `jim64_audio_tick`, so these events are informational: subtitles, enemy hearing, and so on.
- Copy `state.position * S` onto your player object, so the camera, triggers and enemies follow Jim.

## 6. Audio
Call `jim64_audio_tick(queued_samples, desired_samples, out)` from your audio feed. It returns stereo
s16 frames at `JIM64_AUDIO_RATE` (44100 Hz). The example host queues about 1470 frames per game frame into an
SDL audio stream. Use `jim64_set_volume` to set the volume.

## 7. Combat
- **Jim attacks your enemies.** Call `jim64_get_attacks(id, out, max)` each tick. Each entry has a kind
  (`JIM64_ATTACK_WHIP` sphere ahead of him, `JIM64_ATTACK_SHOT` projectile with `prev_position` for
  swept tests), a position, a radius and damage. On a hit, call `jim64_attack_hit(id, attack.handle)` so the
  shot is used up.
- **Your enemies hurt Jim.** `jim64_take_damage(id, amount, src_x, src_y, src_z)` gives the hurt
  stagger, knock-back away from the source, a hurt yell and invincibility frames. Check
  `state.invincible` first if your game has its own cooldown.
- **Death.** At health 0 the death animation plays and the death cry sounds. `state.dying` stays 1 for
  about 155 ticks, then lives drop by 1 and health returns to 100. Respawn him wherever you like with
  `jim64_set_position`. When `lives` reaches 0, apply your own game-over.
- Use `jim64_kill`, `jim64_heal`, `jim64_set_health`, `jim64_set_lives`, `jim64_set_invincibility`,
  `jim64_give_weapon` / `jim64_set_weapon` for pickups, scripts and debugging.

## 8. State image
libjim64 runs EWJ3D's real code on top of a snapshot of the game's 8 MB RDRAM, taken between two frames
in the hub with Jim under player control. `tools/setup.py` makes it as `jim64-state.bin` with the state
maker (`tools/statemaker/`, `build/jim_statemaker.exe <ROM> <out>`): it boots the game from its entry point
on a small threaded libultra layer, presses Start and A through the legal screen, title, file select and
opening comic, waits until Jim is in the hub and unlocked, closes the hub's hint message (while one is up the
game ignores damage), and writes RDRAM in N64 byte order. `jim64_global_init` rejects an image that has no
player object.

The image is derived from the user's ROM, so ship it like the ROM: the user supplies it, or it is
generated on their machine.

## 9. Limits
- One Jim per process (EWJ3D's player object is a singleton).
- Not thread-safe; call everything from one thread.
- Level-object-only sequences are not included (see `MOVES.md`).
