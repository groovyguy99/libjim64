// Earthworm Jim 3D (USA) addresses used by libjim64. Every address was found by profiling and reading
// the recompiled game (see docs/RE_NOTES.md).
#pragma once
#define JIM64_ADDR_PLAYER_PTR   0x800AF148u  // Jim's player object pointer
#define JIM64_ADDR_CAMERA_PTR   0x800AF154u  // world/camera object passed to the world update
#define JIM64_ADDR_INPUT_STATE  0x800D40D8u  // input state block (arg of func_80083C34)
#define JIM64_ADDR_DT           0x800D2790u  // float frame time scale
#define JIM64_ADDR_FRAME_SCALE  0x800AF164u  // float: elapsed time / 0.05 s (func_8008227C); drives animation speed
#define JIM64_ADDR_FRAME_SCALE2 0x800AF168u
#define JIM64_ADDR_PAD          0x800C67EEu  // OSContPad copy
#define JIM64_ADDR_HEALTH       0x800C690Eu  // u16 suit power
#define JIM64_ADDR_LIVES        0x800C6912u
#define JIM64_ADDR_AMMO_TABLE   0x800C6916u
#define JIM64_ADDR_MARBLES      0x800E9FF2u

// player object fields
#define JIM64_OFF_POS        0x30   // vec3f
#define JIM64_OFF_PREVPOS    0x358  // vec3f (position before this frame's move)
#define JIM64_OFF_STATE      0x2F0  // u32 state
#define JIM64_OFF_LOCK       0x290  // u32 nonzero = scripted (no player control)
#define JIM64_OFF_INPUT_A    0x32A  // u8 processed input
#define JIM64_OFF_INPUT_B    0x32C  // u16 processed input

// functions
#define JIM64_FN_INPUT        0x80083C34u  // (a0 = &input state) reads pad, fills Jim inputs
#define JIM64_FN_PLAYER_PRE   0x80051BE0u  // (f12 = dt*1.5, a1 = Jim)
#define JIM64_FN_PLAYER       0x80052938u  // (a0 = Jim) player object update: movement, moves, anim
#define JIM64_FN_MOVE         0x80032E50u  // Jim movement/physics step

#define JIM64_FLOOR_REACH 4.0f    // floor probe starts this far above Jim's feet (= max step-up height)
#define JIM64_WALL_LIFT   4.0f    // wall sphere centre = feet + this (mid-body), so lips below it are steps
#define JIM64_LEDGE_REACH 9.5f    // ledge tops up to this far above his feet can be grabbed (game: within 9)
#define JIM64_FN_DRAW 0x80053D0Cu
#define JIM64_FN_ANIM_LOAD 0x80012800u  // (anim, frame, 1): DMA animation frame vertices from ROM
#define JIM64_ADDR_ORIGIN_SHIFT 0x800A6F08u
#define JIM64_FN_WEAPON_UPDATE 0x800507B4u
#define JIM64_FN_WEAPON_MATRIX 0x800545A8u
#define JIM64_FN_ANIM_EVENTS 0x80060830u
#define JIM64_ADDR_WORLD_PTR 0x800AF154u
#define JIM64_FN_PARTICLES 0x800759D0u
#define JIM64_ADDR_CAM_RIGHT_X 0x800E9C10u  // camera basis used to turn the stick into a direction
#define JIM64_ADDR_CAM_FWD_X   0x800E9C18u
#define JIM64_ADDR_CAM_RIGHT_Z 0x800E9C30u
#define JIM64_ADDR_CAM_FWD_Z   0x800E9C38u
#define JIM64_ADDR_NO_BACKTRACK 0x800E9D4Eu
#define JIM64_FN_DEATH 0x80037C20u
#define JIM64_ADDR_SOUND_BANK 0x800D3720u  // sound manager (voice channel +0x1D0, commentary latches +0x4C5/+0x4C6/+0x4C8)
#define JIM64_ADDR_LISTENER   0x800E9BD0u  // camera/listener object the sound calls take
