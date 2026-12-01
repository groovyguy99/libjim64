// libjim64 - Earthworm Jim (Earthworm Jim 3D, N64) as a drop-in character library.
// Modelled on libsm64's API: the game's own recompiled player code drives Jim; the host
// supplies the world (collision), input, and draws/plays what libjim64 hands back.
#pragma once
#include <stdint.h>
#include <stddef.h>

#ifdef _WIN32
  #ifdef LIBJIM64_BUILD
    #define JIM64_API __declspec(dllexport)
  #else
    #define JIM64_API __declspec(dllimport)
  #endif
#else
  #define JIM64_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Units: EWJ3D world units, Y up. libjim64 does not rescale; hosts convert (see docs/INTEGRATION.md).

typedef void (*Jim64DebugPrintFunc)(const char* msg);

// ---- Collision: the host's world -----------------------------------------------------------------
typedef struct {
    // Height of the highest floor at or below (x, y + 'reach', z). Return -10000 for none.
    // normal_out: unit normal of that floor. surface_out: Jim64Surface type.
    float (*find_floor)(void* user, float x, float y, float z, float normal_out[3], int* surface_out);
    // Push a sphere (centre pos, radius) out of walls. Return 1 if anything was hit and
    // fill wall_normal_out with the (horizontal) normal of the strongest wall.
    int (*resolve_walls)(void* user, float pos[3], float radius, float wall_normal_out[3]);
    // Optional (may be NULL). Height of the lowest ceiling above (x, y, z); return 20000 for none.
    // Jim (8 units tall) is kept under it and a jump stops rising when his head bumps it.
    float (*find_ceiling)(void* user, float x, float y, float z);
    // Optional (may be NULL). Water surface height at x,z or -10000 for none. EWJ3D's Jim cannot swim:
    // he walks on the bottom; Jim64State.in_water is reported so the host can apply its own water rules
    // (or give the floor JIM64_SURFACE_DEATH for deadly liquids).
    float (*find_water)(void* user, float x, float z);
} Jim64Collision;

// Floor surface types (find_floor's *surface_out): EWJ3D's own floor codes, which drive Jim's reactions
// exactly as in the game (verified with tests/move_sweep.c SURF=n).
enum {
    JIM64_SURFACE_DEFAULT = 0,
    JIM64_SURFACE_HOT     = 1,  // scalding floor: hot-foot dance (action 22), -25 per bounce, yells
    JIM64_SURFACE_DEATH   = 2,  // instant death (spikes, acid): death sequence
    JIM64_SURFACE_HOT2    = 3,  // as HOT (second hot material); hurts even while invincible
    JIM64_SURFACE_HURT    = 4,  // painful floor: -10, knock-back + hurt yell, then brief invincibility
    JIM64_SURFACE_PIT     = 7,  // bottomless pit: reported while falling over it -> pit death cry + death
};

// ---- Input -----------------------------------------------------------------------------------------
// Buttons (N64 bit layout, same as libultra CONT_*): Jim's moves are bound as in EWJ3D.
enum {
    JIM64_BTN_A       = 0x8000,  // jump (hold = higher; double tap in air = head helicopter)
    JIM64_BTN_B       = 0x4000,  // head-whip / melee
    JIM64_BTN_Z       = 0x2000,  // fire current gun
    JIM64_BTN_START   = 0x1000,
    JIM64_BTN_DUP     = 0x0800, JIM64_BTN_DDOWN = 0x0400, JIM64_BTN_DLEFT = 0x0200, JIM64_BTN_DRIGHT = 0x0100,
    JIM64_BTN_L       = 0x0020,  // strafe / aim
    JIM64_BTN_R       = 0x0010,  // cycle weapon
    JIM64_BTN_CUP     = 0x0008, JIM64_BTN_CDOWN = 0x0004, JIM64_BTN_CLEFT = 0x0002, JIM64_BTN_CRIGHT = 0x0001,
};

typedef struct {
    uint16_t buttons;
    float stick_x, stick_y;      // -1..1, +y = forward (away from camera)
    float cam_look_x, cam_look_z; // camera forward on the ground plane (host camera)
} Jim64Inputs;

// ---- State / output --------------------------------------------------------------------------------
typedef struct {
    float position[3];
    float velocity[3];
    float facing_angle;          // radians, around Y
    int16_t health;              // EWJ "suit power" percent
    int16_t lives;
    uint32_t action;             // Jim's state machine id (see docs/MOVES.md)
    uint32_t anim_id;
    int16_t weapon;              // current gun index
    int16_t ammo;                // ammo for current gun (-1 = infinite)
    uint8_t on_ground;
    uint8_t in_water;
    uint8_t dying;               // 1 while the death sequence plays (fall-over anim + death cry, ~5 s);
                                 // when it ends Jim has one life less and full health. After a pit death,
                                 // move him back to solid ground with jim64_set_position.
    uint8_t invincible;          // 1 during the blink after a hit (no damage taken)
} Jim64State;

#define JIM64_GEO_MAX_TRIANGLES 4096
typedef struct {
    // num_triangles*3 vertices. Positions in world space.
    float* position;  // xyz
    float* normal;    // xyz
    float* color;     // rgb 0..1
    float* uv;        // atlas uv 0..1
    // Optional (may be NULL): for hosts that draw with the original N64 textures instead of the atlas.
    int16_t* tex_index; // per triangle: texture index (jim64_texture_info) or -1 = untextured
    float* tex_st;      // per vertex: texel coordinates inside that texture (may run past its size: wrap)
    uint16_t num_triangles;
} Jim64GeometryBuffers;

#define JIM64_TEXTURE_WIDTH  1024
#define JIM64_TEXTURE_HEIGHT 1024

// One of Jim's original textures inside the atlas (RGBA8, 1 px clamp border around it).
typedef struct {
    uint16_t atlas_x, atlas_y, width, height;
    uint8_t wrap_s, wrap_t;      // N64 tile modes: bit0 mirror, bit1 clamp
    uint32_t hash;               // content hash (stable across runs; use it to cache uploads)
} Jim64TextureInfo;

// Sound events produced this tick (EWJ3D sound ids). The audio itself is mixed by jim64_audio_tick;
// these are for hosts that want to react (subtitles, own mixer, enemy hearing). kinds[i] tells sound
// effects (footsteps, whip crack, guns) from Jim's voice (quips, grunts, hurt yells, death cry).
#define JIM64_MAX_SOUND_EVENTS 16
#define JIM64_SOUND_SFX   0
#define JIM64_SOUND_VOICE 1
typedef struct {
    uint16_t ids[JIM64_MAX_SOUND_EVENTS];
    uint8_t kinds[JIM64_MAX_SOUND_EVENTS];
    uint8_t count;
} Jim64SoundEvents;

// ---- Lifetime ---------------------------------------------------------------------------------------
// rom: your own Earthworm Jim 3D (USA) ROM, any byte order. state_image: jim64-state.bin
// (see docs/INTEGRATION.md, "State image") - the game's memory between two frames, from which Jim is resumed.
// texture_out: JIM64_TEXTURE_WIDTH*HEIGHT*4 RGBA8 bytes receiving Jim's texture atlas (may be NULL).
JIM64_API int  jim64_global_init(const uint8_t* rom, size_t rom_size, const uint8_t* state_image, size_t state_size,
                                 uint8_t* texture_out, Jim64DebugPrintFunc debug_print);
JIM64_API void jim64_global_terminate(void);
JIM64_API void jim64_set_collision(const Jim64Collision* collision, void* user);

// One Jim at a time (EWJ3D's player object is a singleton). Returns id 0, or -1.
JIM64_API int32_t jim64_jim_create(float x, float y, float z);
JIM64_API void    jim64_jim_delete(int32_t id);
// Advance one game frame (EWJ3D runs Jim at 30 Hz).
JIM64_API void jim64_jim_tick(int32_t id, const Jim64Inputs* inputs, Jim64State* out_state,
                              Jim64GeometryBuffers* out_geometry, Jim64SoundEvents* out_sounds);

// ---- Attacks (so Jim can hurt the host's enemies) -------------------------------------------------------
// After each jim64_jim_tick, read Jim's live hit volumes and test them against your own enemies. Call
// jim64_attack_hit when a shot connects so it stops (melee volumes may hit several targets; ignore repeats
// by `handle` + your own cooldown). Positions are in the same units as Jim64State.position.
#define JIM64_ATTACK_WHIP 1          // head whip (B), a sphere in front of Jim's head
#define JIM64_ATTACK_SHOT 2          // a projectile from the current gun (Z)
#define JIM64_MAX_ATTACKS 32
typedef struct {
    uint8_t kind;                // JIM64_ATTACK_*
    int8_t weapon;               // gun slot for shots, -1 for melee
    int16_t damage;              // suggested damage (EWJ3D enemy hit points are 1..8)
    float position[3];
    float velocity[3];           // per tick
    float prev_position[3];      // where it was one tick ago: test the segment prev -> position (shots are fast)
    float radius;
    uint32_t handle;             // stable while the attack lives
} Jim64Attack;
JIM64_API int  jim64_get_attacks(int32_t id, Jim64Attack* out, int max_count);
JIM64_API void jim64_attack_hit(int32_t id, uint32_t handle);

// ---- Host-side control (what libsm64 calls set_*) -------------------------------------------------
JIM64_API void jim64_set_position(int32_t id, float x, float y, float z);
JIM64_API void jim64_set_angle(int32_t id, float radians);
JIM64_API void jim64_set_velocity(int32_t id, float vx, float vy, float vz);
JIM64_API void jim64_set_health(int32_t id, int16_t health);
JIM64_API void jim64_take_damage(int32_t id, int16_t amount, float src_x, float src_y, float src_z);
// EWJ3D has 13 weapon slots (0 = pocket rocket blaster). R cycles through the slots that have ammo.
#define JIM64_WEAPON_COUNT 13
JIM64_API void jim64_set_weapon(int32_t id, int16_t weapon, int16_t ammo);   // select (ammo < 0 keeps it)
JIM64_API void jim64_give_weapon(int32_t id, int16_t weapon, int16_t ammo);  // set ammo without selecting
JIM64_API void jim64_set_lives(int32_t id, int16_t lives);
JIM64_API void jim64_heal(int32_t id, int16_t amount);                 // refill suit power (max 100)
JIM64_API void jim64_kill(int32_t id);                                 // plays the death sequence, costs a life
JIM64_API void jim64_set_invincibility(int32_t id, int16_t frames);    // the game's post-hit timer (Jim+0x318)

// ---- Audio --------------------------------------------------------------------------------------------
// Run EWJ3D's own audio engine for one audio frame, like libsm64's sm64_audio_tick: num_queued is the
// number of stereo frames your device still has queued, out receives interleaved stereo s16 at
// JIM64_AUDIO_RATE (needs room for 2*2048 samples). Returns stereo frames written.
#define JIM64_AUDIO_RATE 44100
JIM64_API uint32_t jim64_audio_tick(uint32_t num_queued, uint32_t num_desired, int16_t* out);
// Play one of Jim's sounds through his own sound player (mixed by jim64_audio_tick), for events the
// host owns: voice=1 for his voice lines (see docs/SOUNDS.md: quips, pickup lines, hurt yells,
// death cries), voice=0 for sound effects. The id is reported in the next tick's Jim64SoundEvents.
JIM64_API void jim64_play_sound(int32_t id, uint16_t sound_id, int voice);
JIM64_API void jim64_set_volume(float v);
JIM64_API int jim64_texture_count(void);
JIM64_API int jim64_texture_info(int index, Jim64TextureInfo* info);

// ---- Raw access (advanced) ------------------------------------------------------------------------------
// Jim's texture atlas (JIM64_TEXTURE_WIDTH*HEIGHT RGBA8). generation changes whenever a new texture was added.
JIM64_API const uint8_t* jim64_texture_atlas(int* generation);
JIM64_API uint8_t* jim64_debug_rdram(void);
JIM64_API uint32_t jim64_debug_call(uint32_t vram, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3);

#ifdef __cplusplus
}
#endif
