// Makes libjim64's state image from your own Earthworm Jim 3D (USA) ROM.
//
// It boots the game from its entry point with the state maker OS layer, presses Start and A through the
// legal screen, title, file select and opening comic until Jim stands in the hub under player control, lets
// the game settle, and writes the 8 MB of RDRAM in N64 byte order (the format jim64_global_init takes).
// Nothing is drawn or played while it runs.
//
// Usage: jim_statemaker <ROM> <output state image> [max frames]
#include "sm.h"
#include "../../src/jim64_addrs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint32_t vram; recomp_func_t* func; } Jim64FuncEntry;
extern const Jim64FuncEntry jim64_func_table[];
extern const size_t jim64_func_count;

// libjim64 replaces these functions with host versions; the state maker runs the game's own.
#define FORWARD(name) void jim64_orig_##name(uint8_t*, recomp_context*); \
    void name(uint8_t* rdram, recomp_context* ctx) { jim64_orig_##name(rdram, ctx); }
FORWARD(func_8002BFF8)
FORWARD(func_8002CF94)
FORWARD(func_8002F0E0)
FORWARD(func_80072088)
FORWARD(func_8007333C)

static int player_ready(void) {
    uint32_t jim = sm_r32(JIM64_ADDR_PLAYER_PTR);
    if (jim < 0x80000000u || jim >= 0x80400000u) return 0;
    // World mode (u16 world+0x168) 0 is the hub; the title and attract demos use other modes.
    uint32_t world = sm_r32(JIM64_ADDR_WORLD_PTR);
    if (world < 0x80000000u || world >= 0x80400000u || sm_r16(world + 0x168) != 0) return 0;
    // The hub's welcome message (u8 +6 of the message state at *0x800A6820) must be closed too: while it is
    // up, the game ignores all damage (func_800080EC in func_8004DBA4).
    return sm_r32(jim + JIM64_OFF_LOCK) == 0;
}

// The hub shows Jim a hint message that its triggers keep reopening. While a message is up
// the game ignores all damage (func_800080EC in func_8004DBA4), so close it the way func_8000806C does.
static void close_message(void) {
    uint32_t m = sm_r32(0x800A6820);
    sm_w32(0x800A6824, 0);
    sm_w16(m + 0, 0); sm_w8(m + 6, 0); sm_w8(m + 0xA, 0); sm_w8(m + 0xD, 0); sm_w32(m + 0x8FC, 0);
    for (int i = 0; i < 3; i++) sm_w8(m + 0x80E + i * 42, 0);
}

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: jim_statemaker <ROM> <output state image> [max frames]\n"); return 1; }
    int max_frames = argc > 3 ? atoi(argv[3]) : 20000;
    if (!sm_load(argv[1], "Earthworm Jim 3D (USA)", "NJME")) return 1;
    if (!sm_rom_sha1_is("eab14f23640cd6148d4888902cdcc00dd6111bf9")) return 1;
    sm_func_table = (const SmFuncEntry*)jim64_func_table; sm_func_count = jim64_func_count;
    sm_ipl3(0x80000400u, 0x400000);
    sm_os_init();
    sm_os_boot(0x80000400u, 0x803FFF00u);
    int ready_frames = 0;
    for (int f = 0; f < max_frames; f++) {
        // Before the hub: press Start, then A (8 frames down, 22 up) through the legal screen, title, file
        // select and opening comic. In the hub: A only, which moves Jim's arrival scene along; Start would pause.
        // Once Jim has been under player control for a while, let go of everything and wait before saving.
        uint32_t world = sm_r32(JIM64_ADDR_WORLD_PTR);
        int in_hub = world >= 0x80000000u && world < 0x80400000u && sm_r16(world + 0x168) == 0;
        int t = f % 60;
        if (ready_frames >= 300) g_sm.pad.buttons = 0;
        else if (t < 8) g_sm.pad.buttons = in_hub ? 0 : 0x1000;
        else if (t >= 30 && t < 38) g_sm.pad.buttons = 0x8000;
        else g_sm.pad.buttons = 0;
        sm_os_retrace();
        uint32_t jim = sm_r32(JIM64_ADDR_PLAYER_PTR);
        if (getenv("SM_LOG") && f % 60 == 0) {
            uint32_t w = sm_r32(JIM64_ADDR_WORLD_PTR);
            sm_log("frame %d buttons %04X world mode %u locked %u message %u", f, g_sm.pad.buttons, sm_r16(w + 0x168),
                   sm_r32(jim + JIM64_OFF_LOCK), sm_r8(sm_r32(0x800A6820) + 6));
        }
        if (player_ready()) {
            ++ready_frames;
            if (ready_frames == 400) close_message();   // the hub's triggers do not run in libjim64, so it stays closed
            if (ready_frames == 400 && !getenv("SM_NOSAVE")) {
                sm_log("Jim is under player control at frame %d", f);
                return sm_save(argv[2], 0x400000) ? 0 : 1;
            }
        } else ready_frames = 0;
    }
    sm_log("Jim did not reach player control in %d frames", max_frames);
    sm_debug_threads();
    return 1;
}
