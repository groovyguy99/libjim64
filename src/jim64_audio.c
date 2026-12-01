// libjim64 audio: runs EWJ3D's own audio engine (the game's sound player + synthesizer, then its audio
// microcode via the recompiled aspMain) and hands out interleaved stereo s16 PCM at 44.1 kHz,
// the way libsm64's sm64_audio_tick does. Jim's sounds are triggered by the game code itself.
#include "jim64_internal.h"
#include "jim64_addrs.h"
#include "funcs.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

int jim64_rsp_run_audio(uint8_t* rdram, const uint32_t* task);
void jim64_rsp_init(void);

#define FN_AUDIO_MSGS   0x8008F288u  // releases finished sample-DMA buffers
#define FN_AUDIO_LEN    0x8008F66Cu  // samples to make this frame, from audio-interface queue length
#define FN_AUDIO_FRAME  0x80094A2Cu  // alAudioFrame(cmdlist, &cmdlen, outbuf, nsamples) -> cmd end
#define ADDR_CMDLIST    0x800CB3C8u  // *: command list base
#define ADDR_OUTBUFS    0x800CB3C4u  // *: 3 x {buf, nsamples}
#define ADDR_UCODE      0x800A2FE0u
#define ADDR_UCODE_DATA 0x800BE2E0u
#define ADDR_BOOT       0x800A3E00u
#define ADDR_BOOT_END   0x800A3ED0u

static int g_buf_index;
static float g_volume = 1.0f;
static Jim64SoundEvents g_events;

void jim64_audio_init(void) { jim64_rsp_init(); g_buf_index = 0; memset(&g_events, 0, sizeof g_events); }
void jim64_audio_shutdown(void) {}

void jim64_audio_note_sound(uint32_t func, uint32_t id) {
    if (g_events.count < JIM64_MAX_SOUND_EVENTS) {
        g_events.ids[g_events.count] = (uint16_t)id;
        g_events.kinds[g_events.count] = func == 0x8007333Cu ? JIM64_SOUND_VOICE : JIM64_SOUND_SFX;
        g_events.count++;
    }
}
int jim64_audio_event_count(void) { return g_events.count; }
void jim64_audio_drop_events_from(int n) { if (n >= 0 && n < g_events.count) g_events.count = (uint8_t)n; }
void jim64_audio_collect(Jim64SoundEvents* s) { *s = g_events; memset(&g_events, 0, sizeof g_events); }
void jim64_set_volume(float v) { g_volume = v < 0 ? 0 : v > 1 ? 1 : v; }

uint32_t jim64_audio_tick(uint32_t num_queued, uint32_t num_desired, int16_t* out) {
    if (!g_jim64.jim_alive || !out) return 0;
    recomp_context* ctx = &g_jim64.ctx;
    (void)num_desired;
    jim64_call(FN_AUDIO_MSGS);

    uint32_t entry = jim64_r32(ADDR_OUTBUFS) + g_buf_index * 8;
    ctx->r4 = (gpr)(int32_t)(num_queued & ~3u);
    jim64_call(FN_AUDIO_LEN);
    uint32_t nsamples = (uint32_t)ctx->r2;
    if (nsamples > 2048) nsamples = 2048;
    jim64_w32(entry + 4, nsamples);
    uint32_t buf = jim64_r32(entry);

    uint32_t cmdlist = jim64_r32(ADDR_CMDLIST);
    uint32_t cmdlen_addr = JIM64_ADDR_SCRATCH;
    jim64_w32(cmdlen_addr, 0);
    ctx->r4 = (gpr)(int32_t)cmdlist; ctx->r5 = (gpr)(int32_t)cmdlen_addr;
    ctx->r6 = (gpr)(int32_t)(buf & 0x1FFFFFFF); ctx->r7 = (gpr)(int32_t)nsamples;
    jim64_call(FN_AUDIO_FRAME);
    uint32_t end = (uint32_t)ctx->r2;
    g_buf_index = (g_buf_index + 1) % 3;
    if (!jim64_r32(cmdlen_addr) || end <= cmdlist) { memset(out, 0, nsamples * 4); return nsamples; }

    uint32_t task[16] = { 0 };
    task[0] = 2;                                  // M_AUDTASK
    task[2] = ADDR_BOOT; task[3] = ADDR_BOOT_END - ADDR_BOOT;
    task[4] = ADDR_UCODE; task[5] = 0x1000;
    task[6] = ADDR_UCODE_DATA; task[7] = 0x800;
    task[12] = cmdlist & 0x1FFFFFFF; task[13] = (end - cmdlist) & ~7u;
    jim64_rsp_run_audio(g_jim64.rdram, task);

    for (uint32_t i = 0; i < nsamples * 2; i++) {
        float v = (int16_t)jim64_r16(buf + i * 2) * g_volume;
        out[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    return nsamples;
}

// The game's "play sound effect" (func_80072088): record the id for Jim64SoundEvents, then play it.
void jim64_orig_func_80072088(uint8_t* rdram, recomp_context* ctx);
RECOMP_FUNC void func_80072088(uint8_t* rdram, recomp_context* ctx) {
    jim64_audio_note_sound(0x80072088u, (uint32_t)MEM_W(0x20, ctx->r29));
    jim64_orig_func_80072088(rdram, ctx);
}

// The game's voice player (func_8007333C, a1 = sound id): Jim's spoken lines, hurt yells and grunts.
void jim64_orig_func_8007333C(uint8_t* rdram, recomp_context* ctx);
RECOMP_FUNC void func_8007333C(uint8_t* rdram, recomp_context* ctx) {
    const uint32_t id = (uint32_t)ctx->r5 & 0xFFFF;
    jim64_orig_func_8007333C(rdram, ctx);
    // v0 = 0 when the line did not start (Jim is already talking); the game retries later.
    if (ctx->r2) jim64_audio_note_sound(0x8007333Cu, id);
}

// ---- Host-triggered sounds --------------------------------------------------------------------------------
// Exactly as Jim's own code calls them: bank 0x800D3720, volume 0x7F, 0x64, then
//   sfx:   func_8007289C(bank, id, 0x7F, 0x64, owner = Jim, owner kind 1)        (e.g. 8004EA84's duck)
//   voice: func_8007333C(bank, id, 0x7F, 0x64, 0x800E9BD0, 0, 1)                   (e.g. 80050348's hurt yell)
void jim64_play_sound(int32_t id, uint16_t sound_id, int voice) {
    if (id != 0 || !g_jim64.jim_alive) return;
    recomp_context* ctx = &g_jim64.ctx;
    const uint32_t sp = JIM64_STACK_TOP;
    ctx->r4 = (gpr)(int32_t)JIM64_ADDR_SOUND_BANK; ctx->r5 = sound_id; ctx->r6 = 0x7F; ctx->r7 = 0x64;
    if (voice) {
        jim64_w32(sp + 0x10, JIM64_ADDR_LISTENER); jim64_w32(sp + 0x14, 0); jim64_w32(sp + 0x18, 1);
        jim64_call(0x8007333Cu);
    } else {
        jim64_w32(sp + 0x10, jim64_jim_ptr()); jim64_w32(sp + 0x14, 1);
        jim64_call(0x8007289Cu);
    }
}
