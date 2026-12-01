# libjim64 progress (resume here)

## Done
- Recompiled EWJ3D code linked as a library (gen/ from EarthwormJimRe3D/recomp via tools/gen_recomp.py).
- Single-threaded libultra layer (src/jim64_runtime.c), ROM + 8 MB state image boot (src/jim64_core.c).
- Host collision overrides: floor func_8002BFF8, walls func_8002CF94.
- Tick (src/jim64_tick.c): input 80083C34 -> player pre 80051BE0 -> player 80052938 -> weapon 800507B4 + weapon matrix 800545A8(jim+0x80, jim, 1).
  Verified headless: idle, run, jump arc + landing, blaster fire, Z attack.
- Renderer (src/jim64_render.c): calls the game's draw-Jim func_80053D0C into a private DL at 0x80410000,
  interprets F3DEX (vtx/tri1/tri2/mtx/dl/textures/TMEM/TLUT/combine prim colour) into world-space triangles.
  World = (dl_pos - origin_shift(D_800A6F08/0C/10 as s15.16)) / 8. 646 tris body, +68 held blaster.
  Texture atlas 1024x1024 RGBA, shelf-packed, hashed. Verified via tools/view_mesh.py renders (tests/out/*.png).

- Held blaster: weapon update 800507B4 + matrix 800545A8(jim+0x80); anim events 80060830(world, jim) (footstep/gun sfx, shot spawns).
- Particles/shots: world pool (world+0xC0, 50 x 0xA8 @ +0xC84, count u16 @ +0xC80) cleared at create, updated by 800759D0(world).
- Audio: vendored recompiled aspMain (src/rsp), jim64_audio_tick runs the game's synth (8008F288/8008F66C/alAudioFrame 80094A2C) at 44100 Hz.
  Sound hook on func_80072088 (id at sp+0x20) -> Jim64SoundEvents. Music + ambience loops stopped at create.
- Controls: A jump, B head-whip, Z fire gun, L/R as in game. Camera steering from Jim64Inputs.cam_look (writes D_FLT_800E9C10/18/30/38).
  Hub no-backtrack flag D_800E9D4E cleared at create.
- Host control: set_position/angle/velocity/health/lives/weapon/invincibility, heal, take_damage (game's 8004DBA4 with hub-mode bypass),
  kill; death sequence 80037C20 runs while Jim+0xF4 == 4 (fall-over anim, -1 life, refill), Jim stays where he fell.
- State: position, velocity, facing_angle, health (Jim+0xFC), lives (+0x100), action (+0x2F0), anim_id (+0xC8), weapon (+0x27C),
  ammo (+0x104 + idx*24), on_ground (+0x454). tests/api_test.exe: 17 checks, all pass.

- Integrated into the example host (src/jim/jim_player.cpp, cmake/Jim.cmake,
  tools/prepare_jim_wrappers.py). Live-tested 2026-11-18 in Mayahem Temple (map B8): idle/walk/run, camera-relative
  steering, wall stops + sliding along walls, walking down slopes/ledges, jump, double-jump head helicopter (action 20),
  head whip (B, action 17), blaster (Z, ammo 250->249), Tooie damage -> jim64_take_damage (hp 100->88), kill/death
  sequence + respawn, J / D-pad-left toggle both ways, audio (EWJ synth mixed through SDL, sfx audible), textured mesh.

- Animation fix 2026-11-18: EWJ3D uses vertex animation; the main loop loads each frame's vertices from ROM with
  func_80012800(anim=Jim+0xC8, frame=Jim+0xCA, 1) before drawing. jim64_render now calls it (JIM64_FN_ANIM_LOAD) so
  idle/run/jump/helicopter/whip/shoot poses all animate (tests/anim_probe.c, tests/frame_probe.c verify).
- Animation speed + smoothness 2026-11-18: the state image froze the frame-step global D_FLT_800AF164/168 at 0.253
  (anims at ~40% speed). jim64_tick now sets it to (1/30)/0.05 each tick (native 20 anim frames/s). jim64_render
  loads frame+1 too and blends the vertex bytes by Jim+0x2C4/Jim+0x2CC so the pose changes smoothly every tick.
- Example host scale 10 -> 16 (Jim as tall as Banjo).

- Perfection pass 2026-11-23: weapon cycling (13 slots, jim64_give_weapon), shot particles drawn (8007C724 + 80005A28),
  attacks API (jim64_get_attacks / jim64_attack_hit; gun + whip beat Tooie enemies live), voice hook func_8007333C
  (Jim64SoundEvents.kinds), hurt reaction 80050650 + hurt yells, death cry + post-death audio silencing, low-power
  commentary 800749EC + voice-channel service 800738C4, hazard surfaces (HOT/DEATH/HOT2/HURT/PIT), ceiling clamp,
  in_water, first-person aim (Jim+0x490=2), duck / duck-dash / duck-jump, ledge grab + climb (wall top in contact
  record +0x14, sphere test override func_8002F0E0), whole sound catalogue (docs/voice_ids.txt, docs/sfx_ids.txt).
- Docs: README.md, docs/MOVES.md, docs/SOUNDS.md, docs/INTEGRATION.md.

## Next (optional)
- Level-object-only sequences (anim 0x21/17/26/39/34) are excluded; see MOVES.md.
- Crawl (action 19) is not reachable from plain input in tests; it seems to need a low-ceiling trigger.
- Multiple Jims per process; ROM-only boot without the state image.

## Tools
- build: `cmd //c "C:\Users\Administrator\Music\libjim64\build.bat" < /dev/null > build.log 2>&1`
- tests: build/api_test.exe <rom> tests/snap_hub.bin, build/jim64_test.exe, build/mesh_dump.exe <rom> tests/snap_hub.bin tests/out/jim, build/dl_probe.exe <rom> <snap> <frame>
- tools/asm.py func_X (repo root), tools/dump.py + callers.py (run inside tools/), tree.py; tests: move_sweep.exe, sound_scan.exe
