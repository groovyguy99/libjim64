// libjim64 core: state image, ticking Jim, collision hooks into the host world.
#include "jim64_internal.h"
#include "jim64_addrs.h"
#include "funcs.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

Jim64Global g_jim64;

void jim64_log(const char* fmt, ...) {
    char buf[512];
    va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    if (g_jim64.log) g_jim64.log(buf); else fprintf(stderr, "[libjim64] %s\n", buf);
}

// ---- RDRAM helpers (recomp layout: 32-bit words host-endian) --------------------------------------
uint32_t jim64_r32(uint32_t a) { return *(uint32_t*)(g_jim64.rdram + (a & 0x7FFFFF)); }
void jim64_w32(uint32_t a, uint32_t v) { *(uint32_t*)(g_jim64.rdram + (a & 0x7FFFFF)) = v; }
float jim64_rf(uint32_t a) { uint32_t v = jim64_r32(a); float f; memcpy(&f, &v, 4); return f; }
void jim64_wf(uint32_t a, float f) { uint32_t v; memcpy(&v, &f, 4); jim64_w32(a, v); }
uint16_t jim64_r16(uint32_t a) { return *(uint16_t*)(g_jim64.rdram + ((a & 0x7FFFFF) ^ 2)); }
void jim64_w16(uint32_t a, uint16_t v) { *(uint16_t*)(g_jim64.rdram + ((a & 0x7FFFFF) ^ 2)) = v; }
uint8_t jim64_r8(uint32_t a) { return g_jim64.rdram[(a & 0x7FFFFF) ^ 3]; }
void jim64_w8(uint32_t a, uint8_t v) { g_jim64.rdram[(a & 0x7FFFFF) ^ 3] = v; }

uint32_t jim64_jim_ptr(void) { return jim64_r32(JIM64_ADDR_PLAYER_PTR); }

// Call a recompiled game function with the current ctx argument registers on libjim64's stack.
void jim64_call(uint32_t vram) {
    recomp_context* ctx = &g_jim64.ctx;
    ctx->r29 = (gpr)(int32_t)JIM64_STACK_TOP;
    ctx->r31 = 0;
    get_function((int32_t)vram)(g_jim64.rdram, ctx);
}

static void ctx_reset(void) {
    memset(&g_jim64.ctx, 0, sizeof g_jim64.ctx);
    g_jim64.ctx.f_odd = &g_jim64.ctx.f0.u32h;
    g_jim64.ctx.status_reg = 0x3400FF01u; // CU1|FR clear, interrupts enabled (irrelevant here)
    g_jim64.ctx.mips3_float_mode = 0;
}

// ---- ROM byte order --------------------------------------------------------------------------------
static int load_rom(const uint8_t* rom, size_t size) {
    if (size < 0x1000) return -1;
    uint8_t* z = (uint8_t*)malloc(size);
    if (!z) return -1;
    uint32_t magic = ((uint32_t)rom[0] << 24) | (rom[1] << 16) | (rom[2] << 8) | rom[3];
    for (size_t i = 0; i < size; i++) {
        if (magic == 0x80371240u) z[i] = rom[i];               // z64
        else if (magic == 0x37804012u) z[i] = rom[i ^ 1];      // v64
        else if (magic == 0x40123780u) z[i] = rom[i ^ 3];      // n64
        else { free(z); jim64_log("not an N64 ROM (magic %08X)", magic); return -1; }
    }
    if (memcmp(z + 0x3B, "NJIE", 4) != 0 && memcmp(z + 0x20, "EARTHWORM JIM 3D", 16) != 0) {
        jim64_log("ROM is not Earthworm Jim 3D (USA): id '%.4s' name '%.20s'", z + 0x3B, z + 0x20);
        free(z); return -1;
    }
    g_jim64.rom = z; g_jim64.rom_size = (uint32_t)size;
    return 0;
}

// ---- Host collision hooks ------------------------------------------------------------------------------
// Default world when the host has not set collision: an infinite flat floor at y = 0.
static float default_floor(void* u, float x, float y, float z, float n[3], int* s) {
    n[0] = 0; n[1] = 1; n[2] = 0; *s = 0; return 0.0f;
}
static int default_walls(void* u, float p[3], float r, float n[3]) { return 0; }
static const Jim64Collision k_default_col = { default_floor, default_walls, NULL, NULL };

void jim64_set_collision(const Jim64Collision* c, void* user) {
    g_jim64.col = c ? c : &k_default_col;
    g_jim64.col_user = user;
}

static uint32_t g_floor_queries, g_wall_queries;

// func_8002BFF8: f0 = floor_height(f12 = x, f14 = z, a2 = vec3f* normal_out, a3 = u8* surface_out)
// EWJ3D's floor query has no Y; libjim64 asks the host for the highest floor below Jim's head.
RECOMP_FUNC void func_8002BFF8(uint8_t* rdram, recomp_context* ctx) {
    float x = ctx->f12.fl, z = ctx->f14.fl;
    uint32_t jim = jim64_jim_ptr();
    float y = (jim ? jim64_rf(jim + JIM64_OFF_POS + 4) : 0.0f) + JIM64_FLOOR_REACH;
    float n[3] = { 0, 1, 0 };
    int surf = 0;
    float h = g_jim64.col->find_floor(g_jim64.col_user, x, y, z, n, &surf);
    g_floor_queries++;
    uint32_t no = (uint32_t)ctx->r6, so = (uint32_t)ctx->r7;
    if (no) { jim64_wf(no, n[0]); jim64_wf(no + 4, n[1]); jim64_wf(no + 8, n[2]); }
    if (so && surf) jim64_w8(so, (uint8_t)surf);
    ctx->f0.fl = (h < -9999.0f) ? -10000.0f : h;
}

// func_8002CF94: u8 hit = walls(a0 = contact record*, a1 = vec3f* pos (in/out), a2,a3,sp+0x10 = move vec,
//                                sp+0x14 = radius)
RECOMP_FUNC void func_8002CF94(uint8_t* rdram, recomp_context* ctx) {
    uint32_t rec = (uint32_t)ctx->r4, pp = (uint32_t)ctx->r5;
    uint32_t rbits = (uint32_t)MEM_W(0x14, ctx->r29);
    float radius; memcpy(&radius, &rbits, 4);
    float p[3] = { jim64_rf(pp), jim64_rf(pp + 4) + JIM64_WALL_LIFT, jim64_rf(pp + 8) };
    float n[3] = { 0, 0, 0 };
    const float feet = p[1] - JIM64_WALL_LIFT;
    int hit = g_jim64.col->resolve_walls(g_jim64.col_user, p, radius, n);
    g_wall_queries++;
    if (hit) {
        jim64_wf(pp, p[0]); jim64_wf(pp + 4, feet); jim64_wf(pp + 8, p[2]);
        if (rec) {
            uint16_t c = jim64_r16(rec + 0x1C);
            if (c < 50) {
                jim64_w32(rec + 0x20 + 4 * c, 0);       // no native triangle
                jim64_w16(rec + 0x340 + 2 * c, 0);
                jim64_w8(rec + 0x3A4 + c, 3);           // contact kind 3 = wall (as the native query)
                jim64_wf(rec + 0xE8 + 12 * c, n[0]);
                jim64_wf(rec + 0xE8 + 12 * c + 4, n[1]);
                jim64_wf(rec + 0xE8 + 12 * c + 8, n[2]);
                jim64_w16(rec + 0x1C, c + 1);
            }
            // rec+0x14 = top of the wall in native units (x8). The player update grabs the ledge when he is
            // falling, facing the wall and his feet are within 9 units below its top (80032E50 -> 80050CCC).
            // Hosts give no wall tops, so find the floor just behind the wall within reach of his hands.
            float top = -10000.0f;
            const float hl = sqrtf(n[0] * n[0] + n[2] * n[2]);
            if (hl > 0.5f) {
                float fn[3]; int fs = 0;
                const float bx = p[0] - n[0] / hl * (radius + 1.0f), bz = p[2] - n[2] / hl * (radius + 1.0f);
                const float h = g_jim64.col->find_floor(g_jim64.col_user, bx, feet + JIM64_LEDGE_REACH, bz, fn, &fs);
                if (h > feet + 0.5f && h < feet + JIM64_LEDGE_REACH && fn[1] > 0.7f) top = h;
            }
            jim64_wf(rec + 0x14, top * 8.0f);
        }
    }
    ctx->r2 = hit ? 1 : 0;
}

// func_8002F0E0: u8 blocked = sphere_blocked(a0 = vec3f* centre, a1 = radius, a2 = u8 objects?, a3 = s16* out,
//                sp+0x10 = u8 floor check, sp+0x14 = mode). Native version tests EWJ's level triangles and solid
//                objects; libjim64 answers from the host world. Used by ledge grab/climb, crawl stand-up and shots.
RECOMP_FUNC void func_8002F0E0(uint8_t* rdram, recomp_context* ctx) {
    const uint32_t pp = (uint32_t)ctx->r4;
    const uint32_t rbits = (uint32_t)ctx->r5;
    float r; memcpy(&r, &rbits, 4);
    const int floor_check = (MEM_W(0x10, ctx->r29) & 0xFF) != 0;
    float p[3] = { jim64_rf(pp), jim64_rf(pp + 4), jim64_rf(pp + 8) };
    int blocked = 0;
    if (floor_check) {
        static const float k[3][2] = { { 0.0f, 0.8f }, { -0.6f, -0.4f }, { 0.6f, -0.4f } };
        for (int i = 0; i < 3 && !blocked; i++) {
            float fn[3]; int fs = 0;
            const float h = g_jim64.col->find_floor(g_jim64.col_user, p[0] + k[i][0] * r, p[1] + r, p[2] + k[i][1] * r, fn, &fs);
            if (h > -9999.0f && p[1] - r < h) blocked = 1;
        }
    }
    if (!blocked) {
        float q[3] = { p[0], p[1], p[2] }, n[3] = { 0, 0, 0 };
        if (g_jim64.col->resolve_walls(g_jim64.col_user, q, r, n)) blocked = 1;
    }
    if (!blocked && g_jim64.col->find_ceiling) {
        if (g_jim64.col->find_ceiling(g_jim64.col_user, p[0], p[1], p[2]) < p[1] + r) blocked = 1;
    }
    ctx->r2 = blocked;
}

// ---- Public lifetime ---------------------------------------------------------------------------------------
int jim64_global_init(const uint8_t* rom, size_t rom_size, const uint8_t* state, size_t state_size,
                      uint8_t* texture_out, Jim64DebugPrintFunc debug_print) {
    jim64_global_terminate();
    g_jim64.log = debug_print;
    if (load_rom(rom, rom_size) != 0) return -1;
    if (state_size != JIM64_RDRAM_SIZE || !state) {
        jim64_log("state image must be %u bytes (got %u)", JIM64_RDRAM_SIZE, (unsigned)state_size);
        return -2;
    }
    g_jim64.rdram = (uint8_t*)calloc(1, JIM64_RDRAM_SIZE);
    for (uint32_t i = 0; i < JIM64_RDRAM_SIZE; i++) g_jim64.rdram[i ^ 3] = state[i];
    if (jim64_jim_ptr() < 0x80000000u || jim64_jim_ptr() >= 0x80400000u) {
        jim64_log("state image has no player object (ptr %08X)", jim64_jim_ptr());
        return -3;
    }
    g_jim64.state_copy = (uint8_t*)malloc(JIM64_RDRAM_SIZE);
    memcpy(g_jim64.state_copy, g_jim64.rdram, JIM64_RDRAM_SIZE);
    ctx_reset();
    jim64_set_collision(NULL, NULL);
    jim64_render_init(texture_out);
    jim64_audio_init();
    g_jim64.initialized = 1;
    jim64_log("initialised: player object at %08X", jim64_jim_ptr());
    return 0;
}

void jim64_global_terminate(void) {
    jim64_audio_shutdown();
    free(g_jim64.rdram); free(g_jim64.rom); free(g_jim64.state_copy);
    Jim64DebugPrintFunc log = g_jim64.log;
    memset(&g_jim64, 0, sizeof g_jim64);
    g_jim64.log = log;
}

void jim64_silence_world(void) {
    // Jim comes alone: stop the level music that was playing in the state image (the game's own
    // song-stop, as func_80001D84 does before starting a new song).
    if (jim64_r8(0x800A9CBEu)) {
        g_jim64.ctx.r4 = (gpr)(int32_t)jim64_r32(0x800A9CB8u); g_jim64.ctx.r5 = 0;
        jim64_call(0x8008BA08u);
        jim64_w8(0x800A9CBEu, 0);
    }
    // The particle pool (world+0xC0: packed list, count u16 at +0xC80, entries of 0xA8 at +0xC84) still
    // holds the hub's ambient particles: empty it so the pool is Jim's alone (shots, sparks, smoke).
    {
        uint32_t pool = jim64_r32(jim64_r32(JIM64_ADDR_WORLD_PTR) + 0xC0);
        if (pool) jim64_w16(pool + 0xC80, 0);
    }
    // ...and every level ambience loop still playing (sound player slots: D_800CB1AC, count
    // D_800CB1A4, stride 0x13C, +0x10 == -1 while playing, +0x44 = handle) via the same stop call.
    {
        uint32_t base = jim64_r32(0x800CB1ACu), n = jim64_r32(0x800CB1A4u);
        for (uint32_t i = 0; i < n && i < 64; i++) {
            uint32_t slot = base + i * 0x13C;
            if (jim64_r32(slot + 0x10) != 0xFFFFFFFFu) continue;
            g_jim64.ctx.r4 = (gpr)(int32_t)jim64_r32(slot + 0x44); g_jim64.ctx.r5 = 0;
            jim64_call(0x8008BA08u);
        }
    }
}

int32_t jim64_jim_create(float x, float y, float z) {
    if (!g_jim64.initialized || g_jim64.jim_alive) return -1;
    memcpy(g_jim64.rdram, g_jim64.state_copy, JIM64_RDRAM_SIZE); // fresh Jim, standing, full health
    ctx_reset();
    jim64_set_position(0, x, y, z);
    g_jim64.jim_alive = 1;
    jim64_silence_world();
    // The hub in the state image keeps a "no backtracking" direction (D_800E9D4E flag, direction
    // D_FLT_800E9C18/9C38): func_80052938 strips any movement against it. Not part of Jim - clear it.
    jim64_w8(JIM64_ADDR_NO_BACKTRACK, 0);
    // Weapon cycling (R, func_8005089C from the pad code) only runs when D_800E022D is set, and it skips
    // weapons without ammo. The hub state image predates getting it: enable it so every weapon the host
    // gives (jim64_give_weapon) can be selected like in the game.
    jim64_w8(0x800E022Du, 1);
    // World mode (u16 world+0x168): the state image is the hub (mode 0), where the game ignores all
    // damage (func_8004DBA4) - hazards, enemies, the host. Jim in a host game is "in a level": mode 2.
    if (!getenv("JIM64_HUBMODE")) jim64_w16(jim64_r32(JIM64_ADDR_WORLD_PTR) + 0x168, 2);
    {   // Jim's commentary state in the world object (func_800749EC): low-power latch armed,
        // no queued line, no pending enemy quip (the hub snapshot holds stale values there).
        const uint32_t b = JIM64_ADDR_SOUND_BANK;
        jim64_w8(b + 0x4C5, 1); jim64_w8(b + 0x4C6, 0); jim64_w32(b + 0x4C8, 0);
    }
    g_jim64.frame = 0;
    return 0;
}

void jim64_jim_delete(int32_t id) { if (id == 0) g_jim64.jim_alive = 0; }

void jim64_set_position(int32_t id, float x, float y, float z) {
    uint32_t j = jim64_jim_ptr();
    for (int k = 0; k < 2; k++) {   // current and previous position, so no sweep from the old spot
        uint32_t o = k ? JIM64_OFF_PREVPOS : JIM64_OFF_POS;
        jim64_wf(j + o, x); jim64_wf(j + o + 4, y); jim64_wf(j + o + 8, z);
    }
}

uint8_t* jim64_debug_rdram(void) { return g_jim64.rdram; }

void jim64_debug_counters(uint32_t* floors, uint32_t* walls) { *floors = g_floor_queries; *walls = g_wall_queries; }

// Debug: call a game function with up to 4 integer args; returns v0.
JIM64_API uint32_t jim64_debug_call(uint32_t vram, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3) {
    recomp_context* ctx = &g_jim64.ctx;
    ctx->r4 = (gpr)(int32_t)a0; ctx->r5 = (gpr)(int32_t)a1; ctx->r6 = (gpr)(int32_t)a2; ctx->r7 = (gpr)(int32_t)a3;
    jim64_call(vram);
    return (uint32_t)ctx->r2;
}


// ---- Host-side control ------------------------------------------------------------------------
// Facing: the game keeps a unit direction (x at +0x2A8, z at +0x2B0) and rebuilds the rotation
// from it via func_8005172C(dir.x, dir.y, dir.z, jim). angle 0 = +Z, pi/2 = +X.
void jim64_set_angle(int32_t id, float radians) {
    if (id != 0 || !g_jim64.jim_alive) return;
    recomp_context* ctx = &g_jim64.ctx;
    float d[3] = { sinf(radians), 0.0f, cosf(radians) };
    uint32_t b[3]; memcpy(b, d, sizeof b);
    ctx->r4 = (gpr)(int32_t)b[0]; ctx->r5 = (gpr)(int32_t)b[1]; ctx->r6 = (gpr)(int32_t)b[2];
    ctx->r7 = (gpr)(int32_t)jim64_jim_ptr();
    jim64_call(0x8005172Cu);
    uint32_t j = jim64_jim_ptr();
    jim64_wf(j + 0x2A8, d[0]); jim64_wf(j + 0x2B0, d[2]);
}

// Velocity in game units per game-step (+0x2D4..+0x2DC).
void jim64_set_velocity(int32_t id, float vx, float vy, float vz) {
    if (id != 0 || !g_jim64.jim_alive) return;
    uint32_t j = jim64_jim_ptr();
    jim64_wf(j + 0x2D4, vx); jim64_wf(j + 0x2D8, vy); jim64_wf(j + 0x2DC, vz);
}

// Suit power (u32 at Jim+0xFC, 0..100) through the game's own setter func_8004DB78(jim, hp).
void jim64_set_health(int32_t id, int16_t health) {
    if (id != 0 || !g_jim64.jim_alive) return;
    recomp_context* ctx = &g_jim64.ctx;
    ctx->r4 = (gpr)(int32_t)jim64_jim_ptr(); ctx->r5 = (gpr)(int32_t)health;
    jim64_call(0x8004DB78u);
}

// Damage the way enemies do it: func_8004DBA4(jim, -amount) - invulnerability window (Jim+0x318),
// hurt voice, death at 0. Source position is accepted for API parity (the game ignores it).
void jim64_take_damage(int32_t id, int16_t amount, float sx, float sy, float sz) {
    (void)sy;
    if (id != 0 || !g_jim64.jim_alive || amount <= 0) return;
    recomp_context* ctx = &g_jim64.ctx;
    // func_8004DBA4 ignores damage while the world mode (u16 world+0x168) is 0/1/5/9/16 (hub,
    // cutscenes, ...). The state image is the hub, so present a normal gameplay mode for the call.
    uint32_t mode_addr = jim64_r32(JIM64_ADDR_WORLD_PTR) + 0x168;
    uint16_t mode = jim64_r16(mode_addr);
    jim64_w16(mode_addr, 2);
    const uint32_t jim = jim64_jim_ptr();
    ctx->r4 = (gpr)(int32_t)jim; ctx->r5 = (gpr)(int32_t)(int16_t)(-amount);
    jim64_call(0x8004DBA4u);
    const int hurt = (int)(ctx->r2 & 0xFF);
    // As every EWJ3D enemy does after a hit that counted: the hurt reaction func_80050650(jim, push x,
    // push up, push z) -> action 1 / hurt anim 0x14, a knock away from the source and a random hurt yell
    // (func_80050348: voice ids 6D/6E/AD/AE/AF/7C/B0/B1). Not while the death sequence takes over.
    if (hurt && jim64_r32(jim + 0xF4) != 4) {
        float dx = jim64_rf(jim + JIM64_OFF_POS) - sx, dz = jim64_rf(jim + JIM64_OFF_POS + 8) - sz;
        float len = sqrtf(dx * dx + dz * dz);
        float push = 1.5f;
        if (len > 1e-3f) { dx = dx / len * push; dz = dz / len * push; } else { dx = 0; dz = 0; }
        ctx->r4 = (gpr)(int32_t)jim;
        ctx->r5 = (gpr)(int32_t)jim64_fbits(dx);
        ctx->r6 = (gpr)(int32_t)jim64_fbits(3.0f);
        ctx->r7 = (gpr)(int32_t)jim64_fbits(dz);
        jim64_call(0x80050650u);
    }
    jim64_w16(mode_addr, mode);
}

// Current gun (index at Jim+0x27C) and its ammo (u32 at Jim+0x104 + idx*24). ammo < 0 keeps it.
void jim64_give_weapon(int32_t id, int16_t weapon, int16_t ammo) {
    if (id != 0 || !g_jim64.jim_alive || weapon < 0 || weapon >= JIM64_WEAPON_COUNT) return;
    jim64_w32(jim64_jim_ptr() + 0x104 + 24u * (uint32_t)weapon, (uint32_t)(ammo < 0 ? 0 : ammo));
}

void jim64_set_weapon(int32_t id, int16_t weapon, int16_t ammo) {
    if (id != 0 || !g_jim64.jim_alive || weapon < 0 || weapon >= JIM64_WEAPON_COUNT) return;
    uint32_t j = jim64_jim_ptr();
    jim64_w32(j + 0x27C, (uint32_t)weapon);
    if (ammo >= 0) jim64_w32(j + 0x104 + 24u * (uint32_t)weapon, (uint32_t)ammo);
}

void jim64_set_lives(int32_t id, int16_t lives) {
    if (id != 0 || !g_jim64.jim_alive) return;
    jim64_w32(jim64_jim_ptr() + 0x100, (uint32_t)(lives < 0 ? 0 : lives));
}

void jim64_heal(int32_t id, int16_t amount) {
    if (id != 0 || !g_jim64.jim_alive || amount <= 0) return;
    int32_t hp = (int32_t)jim64_r32(jim64_jim_ptr() + 0xFC) + amount;
    jim64_set_health(id, (int16_t)(hp > 100 ? 100 : hp));
}

void jim64_kill(int32_t id) {
    if (id != 0 || !g_jim64.jim_alive) return;
    jim64_w32(jim64_jim_ptr() + 0x318, 0);   // drop any invulnerability so the hit lands
    jim64_take_damage(id, 1000, 0, 0, 0);
}

void jim64_set_invincibility(int32_t id, int16_t frames) {
    if (id != 0 || !g_jim64.jim_alive) return;
    jim64_w32(jim64_jim_ptr() + 0x318, (uint32_t)(frames < 0 ? 0 : frames));
}
