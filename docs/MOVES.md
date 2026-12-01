# Jim's moves (libjim64)

Every move runs through EWJ3D's own code: input dispatch `func_80083C34`, then the player update
`func_80052938` → `func_80032E50`. libjim64 adds no movement code of its own. `Jim64State.action` is the
game's state id (`Jim+0x2F0`). `anim_id` is the vertex animation (`Jim+0xC8`).

Every row below was verified headless with `build/move_sweep.exe`, and most also live in the example host.

## Controls (N64 layout, `JIM64_BTN_*`)
| Input | Move | action | anim | sound |
|---|---|---|---|---|
| stick | walk / run (analogue speed, camera-relative via `cam_look`) | 0 | 2 walk, 1 run, 3 idle | sfx 1/2 footsteps |
| A | jump (hold = higher) | 2 (1 airborne) | 6 | sfx 7B |
| A in the air | head helicopter: slow glide | 20 | 29 | sfx 6B |
| B | head whip | 17 | 25 | whip crack |
| B while running | running/directional whip | 16 (9 directional) | 25 | sfx 78 |
| Z | fire the current gun | (overlay on any action) | 7 / 8 / 9 upper body | sfx 66 / 68 / 69 (blaster), others per gun |
| C-down | duck (about 10 ticks, then he stands back up) | 18 | 27 | sfx 6C |
| B while ducked | sliding dash whip (moves about 32 units) | 16 | 25 | sfx 78 |
| A while ducked | duck jump | 2 | 6 | sfx 7B |
| hold B during a whip | whip keeps spinning (loops frames 5–13) | 17 | 25 | |
| R + C-up | first-person aim (stick aims; C-up / C-left / C-right / R leave it) | 24 | | |
| R | cycle to the next gun that has ammo | | gun mesh changes | |
| fall onto a wall top, facing it | ledge grab, then pull-up | 13 | 19, then 3 | |

## Reactions (driven by the game, no input)
| Trigger | Reaction | action | anim | sound |
|---|---|---|---|---|
| `jim64_take_damage` / hurt floor | knock-back stagger, then about 40 ticks of blinking invincibility | 1 | 20 | random hurt yell: VOICE 6D 6E 7C AD AE AF B0 B1 |
| `JIM64_SURFACE_HOT` / `HOT2` floor | hot-foot dance, -25 per bounce | 22 | 24 | hurt yells each bounce |
| `JIM64_SURFACE_HURT` floor | -10 per hit, knock-back | 1 | 20 | hurt yell |
| `JIM64_SURFACE_DEATH` floor | instant death | death seq | 22 | VOICE 77 |
| `JIM64_SURFACE_PIT` (falling over it) | pit death | death seq | | VOICE 7A |
| health reaches 0 / `jim64_kill` | death sequence (falls over, about 155 ticks), then -1 life and health back to 100 | `dying=1` | 22 | VOICE 77 |
| health < 20 | "low power" commentary, once per dip | | | VOICE 70 / 75 / 76 / 77, 71 queued |
| ceiling (`find_ceiling`) | head bump stops the jump | | | |

## Weapons
There are 13 weapon slots (`JIM64_WEAPON_COUNT`). Ammo lives in the 24-byte records at `Jim+0x104`. Slot 0 is
the blaster (pocket rocket). R cycles only through slots that have ammo. Each slot has its own gun mesh, fire
animation, sound and projectile. Shots come back as `JIM64_ATTACK_SHOT` from `jim64_get_attacks`, and the
renderer draws them. Some guns can only fire in first-person (`Jim+0x498`, gun types 0/A/B/C/E/F), which is
faithful to the game.

## Not part of the character (needs EWJ3D's levels)
Some animations are only reached from EWJ3D level objects, called through function-pointer tables with no
static caller in Jim's code:
- anim 0x21 + VOICE 148 (`func_80064534` → `80052778`)
- anim 17 (`func_8006929C`)
- anim 26 (`func_8006EFDC`)
- anim 39 (`func_80070014`)
- anim 34 + VOICE 97 (`func_8004C9DC` from `80066D00`, the action-25 level-exit sequence)

Like libsm64 without SM64's objects, these are left out. A host that wants one can call it with
`jim64_debug_call`. EWJ3D's Jim cannot swim: in water he walks on the bottom, and `in_water` is reported so
the host can add its own rules.
