#include "jim64_internal.h"
#include "jim64_addrs.h"
#include <math.h>
#include <string.h>

static int8_t stick(float v) {
    if (v > 1) v = 1; if (v < -1) v = -1;
    return (int8_t)lrintf(v * 80.0f);
}

void jim64_jim_tick(int32_t id, const Jim64Inputs* in, Jim64State* st, Jim64GeometryBuffers* geo, Jim64SoundEvents* snd) {
    if (!g_jim64.jim_alive || id != 0) return;
    recomp_context* ctx = &g_jim64.ctx;
    uint32_t jim = jim64_jim_ptr();

    if (in) {
        g_jim64.pad.buttons = in->buttons;
        g_jim64.pad.stick_x = stick(in->stick_x);
        g_jim64.pad.stick_y = stick(in->stick_y);
        // Camera-relative steering: the game turns the stick into a world direction with its camera
        // basis (func_80083C34: dir.x = C10*sx + C18*sy, dir.z = C30*sx + C38*sy). Feed it the host's
        // camera: forward F on the ground plane, right = F x up (right-handed, Y up).
        float fx = in->cam_look_x, fz = in->cam_look_z, l = sqrtf(fx * fx + fz * fz);
        if (l > 1e-6f) {
            fx /= l; fz /= l;
            jim64_wf(JIM64_ADDR_CAM_RIGHT_X, -fz); jim64_wf(JIM64_ADDR_CAM_FWD_X, fx);
            jim64_wf(JIM64_ADDR_CAM_RIGHT_Z,  fx); jim64_wf(JIM64_ADDR_CAM_FWD_Z, fz);
        }
    }

    float before[3];
    for (int k = 0; k < 3; k++) before[k] = jim64_rf(jim + JIM64_OFF_POS + 4 * k);

    // 0. frame time: EWJ3D's main loop (func_8008227C) sets a global step = elapsed seconds / 0.05 that
    //    advances animation frames (Jim+0x2C4 += step until it reaches Jim+0x2CC) and particles. The state
    //    image froze whatever the recomp measured (~0.25, i.e. animations at ~40% speed). libjim64 ticks
    //    at a fixed 30 Hz, so the step is (1/30) / 0.05.
    jim64_wf(JIM64_ADDR_FRAME_SCALE, (1.0f / 30.0f) / 0.05f);
    jim64_wf(JIM64_ADDR_FRAME_SCALE2, (1.0f / 30.0f) / 0.05f);

    const int tick_events = jim64_audio_event_count();
    // First-person look (action 24, R + C-up) is a camera mode: EWJ3D's camera (func_8000EE78) zooms in
    // and sets Jim+0x490 = 2 when it is in place, which is what lets C-up/C-left/C-right/R leave it again
    // (8004DFF0). The host owns the camera, so report "in place" at once; Jim aims/fires along his facing.
    if (jim64_r32(jim + JIM64_OFF_STATE) == 24 && jim64_r8(jim + 0x490) == 0) jim64_w8(jim + 0x490, 2);
    // 1. input: the game's own pad processing (fills Jim's input fields)
    ctx->r4 = (gpr)(int32_t)JIM64_ADDR_INPUT_STATE;
    jim64_call(JIM64_FN_INPUT);

    // Death: a lethal hit (func_8004DBA4) sets Jim+0xF4 = 4. The world update then runs only the
    // death sequence func_80037C20(jim) (fall-over anim, life loss, refill) instead of the player.
    if (jim64_r32(jim + 0xF4) == 4) {
        const int death_events = jim64_audio_event_count();
        ctx->r4 = (gpr)(int32_t)jim;
        jim64_call(JIM64_FN_DEATH);
        // When it finishes the game would warp Jim to its own checkpoint; respawning is the host's
        // call (like libsm64), so keep him where he fell. The host can jim64_set_position after.
        if (jim64_r32(jim + 0xF4) != 4) {
            jim64_set_position(id, before[0], before[1], before[2]);
            // The game restarts its level (music, ambience, hub particles) as the sequence ends: not Jim's.
            jim64_silence_world();
            jim64_audio_drop_events_from(death_events);
            g_jim64.post_death = 3;
        }
    } else {
        // 2. player pre-update + player object update (movement, moves, animation, sounds)
        float dt = jim64_rf(JIM64_ADDR_DT);
        ctx->f12.fl = dt * 1.5f;
        ctx->r5 = (gpr)(int32_t)jim;
        jim64_call(JIM64_FN_PLAYER_PRE);
        ctx->r4 = (gpr)(int32_t)jim;
        jim64_call(JIM64_FN_PLAYER);

        // 2b. animation events for Jim (footstep / gun / whip sounds and shot spawns keyed to anim frames),
        //     as world update does: func_80060830(world, jim)
        ctx->r4 = (gpr)(int32_t)jim64_r32(JIM64_ADDR_WORLD_PTR); ctx->r5 = (gpr)(int32_t)jim;
        jim64_call(JIM64_FN_ANIM_EVENTS);

        // 3. weapon: charge/ammo bookkeeping and the held weapon's matrix (Jim+0x80), exactly as the
        //    game's world update does (func_8003C880 -> 800507B4, 800545A8(jim+0x80, jim, 1)).
        ctx->r4 = (gpr)(int32_t)jim;
        jim64_call(JIM64_FN_WEAPON_UPDATE);
        ctx->r4 = (gpr)(int32_t)(jim + 0x80); ctx->r5 = (gpr)(int32_t)jim; ctx->r6 = 1;
        jim64_call(JIM64_FN_WEAPON_MATRIX);
    }

    // 4. Jim's shots / muzzle flashes / impact effects live in the world particle pool: run the
    //    game's particle updater (func_800759D0(world)); it moves them and collides them with the
    //    host's surfaces through the floor/wall overrides.
    // 2b. ceilings (EWJ3D has no ceiling query of its own; levels are open): keep Jim's head under the
    //     host's ceiling and kill his upward speed (Jim+0x2D8) when he bumps it.
    if (g_jim64.col->find_ceiling) {
        const float x = jim64_rf(jim + JIM64_OFF_POS), y = jim64_rf(jim + JIM64_OFF_POS + 4), z = jim64_rf(jim + JIM64_OFF_POS + 8);
        const float c = g_jim64.col->find_ceiling(g_jim64.col_user, x, y, z);
        if (c < 19999.0f && y + JIM64_HEIGHT > c) {
            jim64_wf(jim + JIM64_OFF_POS + 4, c - JIM64_HEIGHT);
            if (jim64_rf(jim + 0x2D8) > 0) jim64_wf(jim + 0x2D8, 0.0f);
        }
    }
    jim64_attack_snapshot();
    ctx->r4 = (gpr)(int32_t)jim64_r32(JIM64_ADDR_WORLD_PTR);
    jim64_call(JIM64_FN_PARTICLES);
    // The world's sound services, as 8003C880 runs them each frame on the sound bank 0x800D3720 with
    // the listener 0x800E9BD0: 80073FA0 / 800738C4 (voice channel: frees finished lines) / 800744A8
    // (3-D sfx), then Jim's commentary func_800749EC(bank, Jim): the "suit power low" lines when health
    // drops under 20 (voice 70/75/76/77), the queued line 71 and per-enemy quips.
    static const uint32_t k_sound_services[1] = { 0x800738C4u };  // 80073FA0/800744A8 are level ambience
    for (int i = 0; i < 1; i++) {
        ctx->r4 = (gpr)(int32_t)JIM64_ADDR_SOUND_BANK; ctx->r5 = (gpr)(int32_t)JIM64_ADDR_LISTENER;
        jim64_call(k_sound_services[i]);
    }
    if (jim64_r32(jim + 0xF4) != 4) {   // no "suit power low" quip over his own death cry
        ctx->r4 = (gpr)(int32_t)JIM64_ADDR_SOUND_BANK; ctx->r5 = (gpr)(int32_t)jim;
        jim64_call(0x800749ECu);
    }
    g_jim64.frame++;

    if (st) {
        memset(st, 0, sizeof *st);
        for (int k = 0; k < 3; k++) st->position[k] = jim64_rf(jim + JIM64_OFF_POS + 4 * k);
        for (int k = 0; k < 3; k++) st->velocity[k] = st->position[k] - before[k];
        st->action = jim64_r32(jim + JIM64_OFF_STATE);
        st->health = (int16_t)jim64_r32(jim + 0xFC);
        st->lives = (int16_t)jim64_r32(jim + 0x100);
        st->facing_angle = atan2f(jim64_rf(jim + 0x2A8), jim64_rf(jim + 0x2B0));
        st->weapon = (int16_t)jim64_r32(jim + 0x27C);
        st->anim_id = jim64_r16(jim + 0xC8);                 // current animation (frame at +0xCA)
        st->on_ground = jim64_r8(jim + 0x454) ? 1 : 0;         // set by the floor snap each frame
        st->dying = jim64_r32(jim + 0xF4) == 4;
        if (g_jim64.col->find_water) {
            const float w = g_jim64.col->find_water(g_jim64.col_user, st->position[0], st->position[2]);
            st->in_water = w > -9999.0f && st->position[1] < w;
        }
        st->invincible = jim64_r32(jim + 0x318) != 0;
        st->ammo = (int16_t)jim64_r32(jim + 0x104 + 24u * (jim64_r32(jim + 0x27C) < JIM64_WEAPON_COUNT ? jim64_r32(jim + 0x27C) : 0));
    }
    if (geo) jim64_render(geo);
    if (g_jim64.post_death > 0 && jim64_r32(jim + 0xF4) != 4) {
        // the level restart the game queues after a death (music, ambience, respawn jingle) is not Jim's
        g_jim64.post_death--;
        jim64_silence_world();
        jim64_audio_drop_events_from(tick_events);
    }
    if (snd) jim64_audio_collect(snd);
}
