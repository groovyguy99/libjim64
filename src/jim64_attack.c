// Jim's hit volumes for the host: the head whip and live gun projectiles.
#include "jim64_internal.h"
#include "jim64_addrs.h"
#include <math.h>
#include <string.h>

// Particle pool (world+0xC0): count u16 at +0xC80, packed entries of 0xA8 bytes from +0xC84.
// Entry word 0: class = w0 & 3, type = (w0 << 1) >> 22; position floats +0x34/+0x38/+0x3C, velocity +0x44.
#define POOL_COUNT 0xC80
#define POOL_FIRST 0xC84
#define POOL_STRIDE 0xA8
#define ACTION_WHIP 17

static uint32_t pool_base(void) { return jim64_r32(jim64_r32(JIM64_ADDR_WORLD_PTR) + 0xC0); }

// Impact sparks / smoke / casings that some guns spawn next to the shot: not hit volumes.
static int is_effect(uint32_t type) { return type == 0x43 || type == 0x45 || type == 0x4B; }

static uint32_t g_whip_handle, g_whip_was;

// Shot positions before the latest particle step, by pool slot (see jim64_attack_snapshot).
#define SNAP_MAX 64
static uint32_t g_snap_w0[SNAP_MAX];
static float g_snap_pos[SNAP_MAX][3];
static uint32_t g_snap_count;

void jim64_attack_snapshot(void) {
    const uint32_t pool = pool_base();
    g_snap_count = 0;
    if (!pool) return;
    const uint32_t count = jim64_r16(pool + POOL_COUNT);
    for (uint32_t i = 0; i < count && i < SNAP_MAX; i++) {
        const uint32_t e = pool + POOL_FIRST + i * POOL_STRIDE;
        g_snap_w0[i] = jim64_r32(e);
        for (int k = 0; k < 3; k++) g_snap_pos[i][k] = jim64_rf(e + 0x34 + 4 * k);
        g_snap_count = i + 1;
    }
}

int jim64_get_attacks(int32_t id, Jim64Attack* out, int max_count) {
    if (id != 0 || !out || max_count <= 0 || !g_jim64.jim_alive) return 0;
    const uint32_t jim = jim64_r32(JIM64_ADDR_PLAYER_PTR);
    int n = 0;

    // Head whip: active for the whole whip action; Jim's head (~4.5 units up) lashes ~4 units forward.
    const uint32_t action = jim64_r32(jim + JIM64_OFF_STATE);
    if (action == ACTION_WHIP) {
        if (!g_whip_was) g_whip_handle = 0x10000000u | (g_jim64.frame & 0x0FFFFFFFu);
        float fx = jim64_rf(jim + 0x2A8), fz = jim64_rf(jim + 0x2B0), l = sqrtf(fx * fx + fz * fz);
        if (l < 1e-4f) { fx = 0; fz = 1; } else { fx /= l; fz /= l; }
        Jim64Attack* a = &out[n++];
        memset(a, 0, sizeof *a);
        a->kind = JIM64_ATTACK_WHIP; a->weapon = -1; a->damage = 1;
        a->position[0] = jim64_rf(jim + JIM64_OFF_POS) + fx * 5.0f;
        a->position[1] = jim64_rf(jim + JIM64_OFF_POS + 4) + 4.5f;
        a->position[2] = jim64_rf(jim + JIM64_OFF_POS + 8) + fz * 5.0f;
        a->radius = 5.0f;   // Jim's whip lashes ~8 units out from his neck
        memcpy(a->prev_position, a->position, sizeof a->position);
        a->handle = g_whip_handle;
    }
    g_whip_was = action == ACTION_WHIP;

    // Gun projectiles: class-0 particles in the pool (libjim64 empties the pool at create, so it only
    // holds Jim's own effects).
    const uint32_t pool = pool_base();
    if (pool) {
        const uint32_t count = jim64_r16(pool + POOL_COUNT);
        const int weapon = (int)jim64_r32(jim + 0x27C);
        for (uint32_t i = 0; i < count && i < 64 && n < max_count; i++) {
            const uint32_t e = pool + POOL_FIRST + i * POOL_STRIDE, w0 = jim64_r32(e);
            const uint32_t type = (w0 << 1) >> 22;
            if ((w0 & 3) != 0 || is_effect(type)) continue;
            Jim64Attack* a = &out[n++];
            memset(a, 0, sizeof *a);
            a->kind = JIM64_ATTACK_SHOT; a->weapon = (int8_t)weapon; a->damage = weapon == 0 ? 1 : 2;
            for (int k = 0; k < 3; k++) a->position[k] = jim64_rf(e + 0x34 + 4 * k);
            const int same = i < g_snap_count && g_snap_w0[i] == w0;
            for (int k = 0; k < 3; k++) {
                a->prev_position[k] = same ? g_snap_pos[i][k] : a->position[k];
                a->velocity[k] = a->position[k] - a->prev_position[k];
            }
            a->radius = 1.5f;
            a->handle = 0x20000000u | i; // pool slot: valid until the next tick
        }
    }
    return n;
}

void jim64_attack_hit(int32_t id, uint32_t handle) {
    if (id != 0 || (handle >> 28) != 2) return;
    const uint32_t pool = pool_base();
    if (!pool) return;
    const uint32_t count = jim64_r16(pool + POOL_COUNT), i = handle & 0xFFFF;
    if (i >= count) return;
    // The pool is a packed list: move the last entry into the freed slot.
    const uint32_t dst = pool + POOL_FIRST + i * POOL_STRIDE, src = pool + POOL_FIRST + (count - 1) * POOL_STRIDE;
    if (dst != src) for (uint32_t k = 0; k < POOL_STRIDE; k += 4) jim64_w32(dst + k, jim64_r32(src + k));
    jim64_w16(pool + POOL_COUNT, (uint16_t)(count - 1));
}
