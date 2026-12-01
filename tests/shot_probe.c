#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static uint32_t r32(uint8_t* r, uint32_t a) { return *(uint32_t*)(r + (a & 0x7FFFFF)); }
static uint16_t r16(uint8_t* r, uint32_t a) { return *(uint16_t*)(r + ((a & 0x7FFFFF) ^ 2)); }
static float rf(uint8_t* r, uint32_t a) { float f; memcpy(&f, r + (a & 0x7FFFFF), 4); return f; }
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    jim64_global_init(rom, rn, st, sn, NULL, NULL); jim64_jim_create(0, 0, 0);
    uint8_t* r = jim64_debug_rdram();
    uint32_t world = r32(r, 0x800AF154), pool = r32(r, world + 0xC0);
    printf("world %08X pool %08X\n", world, pool);
    Jim64State s; int wpn = argc > 3 ? atoi(argv[3]) : 0;
    jim64_give_weapon(0, wpn, 50); jim64_set_weapon(0, wpn, -1);
    for (int f = 0; f < 60; f++) {
        Jim64Inputs in = {0}; in.cam_look_z = 1;
        if (f >= 5 && f < 12) in.buttons = JIM64_BTN_Z;
        if (f >= 30 && f < 33) in.buttons = JIM64_BTN_B;
        jim64_jim_tick(0, &in, &s, NULL, NULL);
        int n = 0, cnt = r16(r, pool + 0xC80);
        if (f >= 12 && f <= 22) for (int i = 0; i < cnt; i++) { uint32_t e = pool + 0xC84 + i * 0xA8; uint32_t w = r32(r, e);
            printf("f%d w%d e%d w0 %08X class %u type %X T %.1f %.1f %.1f v %.2f %.2f %.2f\n", f, wpn, i, w, w & 3, (w << 1) >> 22, rf(r, e + 0x34), rf(r, e + 0x38), rf(r, e + 0x3C), rf(r, e + 0x44), rf(r, e + 0x48), rf(r, e + 0x4C)); }
        continue;
        printf("f%2d jim %.1f %.1f %.1f anim %d active %d count %u\n", f, s.position[0], s.position[1], s.position[2], s.anim_id, n, r16(r, pool + 0xC80));
    }
}
