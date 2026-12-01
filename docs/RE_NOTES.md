# libjim64 reverse-engineering notes (EWJ3D USA, recomp in Music\EarthwormJimRe3D)

Method: profiler build (`python tools/patch_recomp.py --prof` in EarthwormJimRe3D, RE3D_CTRL `prof <frames> <file>`)
writes per-function entry counts + caller edges (`E callee parent count`). Tools here: tools/asmidx.py, dump.py,
callers.py, tree.py `python tree.py <prof.txt> <rootaddr> <depth>`.

## Frame structure (game thread)
- 800870D4 game main loop -> 8003C880 (per-frame world update) and 8003A7F8 (display list build)
- 8003C880 -> 800759D0 physics world step, 8000F514, 80052938 (object update) ...
- 80052938 -> **80032E50 player (Jim) update** (only caller). Children:
  8003008C, 80031BCC (ground movement step: calls floor 8 times, wall 1), 80032330, 80032594 -> 8002F0E0,
  800316A0 (airborne step, seen only while jumping), 8004DFAC, 8004F984, 80050F50 (run), 800635A8 (run anim?).
- Jim object pointer *(800AF148) = 0x800C6810 in hub; pos floats +0x34/+0x38/+0x3C (Y up at +0x38? moon jump used +0x34 -- verify).

## Collision choke points (to be replaced by host geometry, libsm64-style)
- 8002BFF8(f12=x, f14=z, a2, a3) find floor: init best = -10000.0f (0xC61C4000), grid lookup dims u16 D_800E9DA4/D_800E9DA6,
  calls 8002CEBC to evaluate plane height, writes result via a2 ($s5) / a3.
- 8002CEBC(f12, f14, a2=plane normal ptr, a3=point) plane height: (n.p - nx*x - nz*z)/ny.
- 8002CF94 (szE24) wall collision candidate (callers 8000D668, 8000DF98, 80027368, 80031BCC).

## Wall collision
- 8002CF94(a0=contact record or NULL, a1=pos vec3* in/out, a2/a3/sp+0x10 = vec3 floats, sp+0x14 = radius float) -> u8 hit.
  Record: u16 count +0x1C (max 50), tri ptr array +0x20, u16 +0x340 tri idx+1, u8 +0x3A4 surface type,
  normals vec3 at +0xE8+12*i (y=0), float +0x14. Internally scales coords x8.
- 80031BCC ground step (a0 record, a1 pos, a2 vec, a3 radius) probes floor at 4 offsets around pos (0.4*, 0.3* radius).

## Collision world (native)
- Floor grid dims u16 D_800E9DA4/A6/A8/AA, cell list D_800E9E4C stride 0x18 -> collision objects:
  bbox shorts +0xB0/B4/B6/BA, flag +0xCC&1, rot floats +0x70/78/90/98, translate +0xA0/A4/A8,
  mesh *(obj+8): verts +0xC, tri index table +0x14 (packed 10-bit vertex indices), surface type at *(obj+0xC)+0x18.

## Input
- 800836FC reads pad via osContGetReadData (80095608) into D_800C67EE (OSContPad: u16 buttons, s8 x, s8 y), D_800C67D0;
  stores derived bytes to Jim +0x32A, +0x32C.

## Per-button newly active functions (hub, 30 frames)
- B/L (fire?): 8002BCA0 8002DDB8 800724A0 80072520 800753C8 800757D0 80082D98 800A1CE0
- Jump (A): 800316A0 (air step), 80032594, 8004E974/8004EFBC/8004F2E8/8004F984, 800516BC, 80058684, sound 8008B798..8008E924, 80092440.. (audio)
- Z: many incl. 80042F0C 8004349C 80044744 800466A4 (likely whip/attack) + audio
- Recomp externs needed to host the code as a library: os*_recomp (threads/mesg/cont/audio interface/SP/VI/PI), do_break,
  get_function, switch_error, pause_self, hooks.
