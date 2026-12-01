# Jim's sounds (libjim64)

All of EWJ3D's sound and voice banks come with the library and play through the game's own synth
(`jim64_audio_tick`, 44100 Hz stereo, aspMain run on the CPU). Nothing is pre-rendered.

Each tick, `Jim64SoundEvents` lists what started: `kinds[i]` is `JIM64_SOUND_SFX` or `JIM64_SOUND_VOICE`.
The game itself triggers every move sound, hurt yell, death cry and commentary line.
`jim64_play_sound(id, sound_id, voice)` plays any line on demand. Use it for events the host owns, such as
pickups, enemy kills or taunts.

## Full catalogue
- `docs/voice_ids.txt`: all 648 audible voice ids (0x000–0x2FF, 587 unique recordings), with duration and peak.
- `docs/sfx_ids.txt`: all 486 audible sound-effect ids (0x000–0x1FF, 456 unique).
- To regenerate them: `build/sound_scan.exe <rom> tests/snap_hub.bin <voice 0/1> <first hex> <last hex> [wavdir]`.
  Pass `wavdir` to also write a WAV for each id.

## Ids Jim's own code uses
| id | kind | when |
|---|---|---|
| 1, 2 | sfx | footsteps / landing |
| 7B | sfx | jump |
| 6B | sfx | head helicopter |
| 6C | sfx | duck |
| 78 | sfx | running whip |
| 66, 68, 69 | sfx | blaster shots (other guns: E0 …) |
| 93 | sfx | level-exit sequence |
| 6D 6E 7C AD AE AF B0 B1 | voice | hurt yells (random, `80050348`) |
| 77 | voice | death cry; also a low-power line |
| 70 75 76 71 | voice | low power (health < 20) commentary (`800749EC`) |
| 7A | voice | falling into a pit |
| 99 | voice | hot-foot |
| 82 | voice | grabbed / thrown by an object (`8004F71C`) |
| 97 | voice | level exit |
| AA | voice | world event line (`8003D4D0`) |
| 48 89 104 135 152 17B 266 | voice | object/pickup quips (`80066D00`) |
| 148 | voice | special-object sequence (anim 0x21) |

The remaining voice ids are EWJ3D's quips, taunts and cut-scene lines. They are all in `voice_ids.txt`
and can be played through `jim64_play_sound`.

## Implementation notes
- Sfx hook: `func_80072088` (id at sp+0x20). Voice hook: `func_8007333C` (a1 = id). A voice line is only
  reported when it actually started (v0 != 0, Jim was not already talking).
- Each tick runs the voice-channel service `800738C4` (it frees finished lines) and the commentary
  `800749EC`. The hub ambience services `80073FA0` and `800744A8` are not run.
- Music and ambience are stopped at create and again after every death, when the game restarts level audio.
