#pragma once
#include "recomp.h"
#include "../include/libjim64.h"
#include <stdint.h>

#define JIM64_RDRAM_SIZE 0x800000u
// libjim64 private area in the (unused by EWJ3D) upper 4 MB of RDRAM.
#define JIM64_PIHANDLE_ADDR 0x80400000u
#define JIM64_STACK_TOP     0x807FFF00u
#define JIM64_ADDR_SCRATCH  0x80400200u

typedef struct { uint32_t vram; recomp_func_t* func; } Jim64FuncEntry;
extern const Jim64FuncEntry jim64_func_table[];
extern const unsigned jim64_func_count;
void jim64_missing_function(uint8_t* rdram, recomp_context* ctx);

typedef struct {
    uint16_t buttons; int8_t stick_x, stick_y;
} Jim64Pad;

typedef struct {
    uint8_t* rdram;          // byte-swapped (recomp layout) 8 MB
    uint8_t* rom; uint32_t rom_size;  // big-endian z64
    recomp_context ctx;
    Jim64Pad pad;
    const Jim64Collision* col;  // host collision callbacks
    void* col_user;
    Jim64DebugPrintFunc log;
    int initialized;
    uint8_t* state_copy;      // pristine state image (recomp layout) for jim64_jim_create
    int jim_alive;
    uint32_t frame;
    int post_death;          // ticks left in which the game's level restart is muted after a death
} Jim64Global;
extern Jim64Global g_jim64;

void jim64_log(const char* fmt, ...);
int jim64_mq_send(uint8_t* rdram, uint32_t mq, uint32_t msg);
void jim64_call(uint32_t vram);

uint32_t jim64_r32(uint32_t a); void jim64_w32(uint32_t a, uint32_t v);
float jim64_rf(uint32_t a); void jim64_wf(uint32_t a, float f);
static inline uint32_t jim64_fbits(float f) { union { float f; uint32_t u; } v; v.f = f; return v.u; }
uint16_t jim64_r16(uint32_t a); void jim64_w16(uint32_t a, uint16_t v);
uint8_t jim64_r8(uint32_t a); void jim64_w8(uint32_t a, uint8_t v);
uint32_t jim64_jim_ptr(void);
void jim64_render_init(uint8_t* texture_out);
void jim64_render(Jim64GeometryBuffers* out);
void jim64_audio_init(void);
void jim64_audio_shutdown(void);
void jim64_audio_collect(Jim64SoundEvents* out);

void jim64_audio_note_sound(uint32_t func, uint32_t id);
void jim64_attack_snapshot(void);
void jim64_silence_world(void);
void jim64_audio_drop_events_from(int count);
int jim64_audio_event_count(void);
#define JIM64_HEIGHT 8.0f   // Jim's standing height in library units
