#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static uint32_t r32(uint8_t* r, uint32_t a) { return *(uint32_t*)(r + (a & 0x7FFFFF)); }
static uint16_t r16(uint8_t* r, uint32_t a) { return *(uint16_t*)(r + ((a & 0x7FFFFF) ^ 2)); }
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    jim64_global_init(rom, rn, st, sn, NULL, NULL); jim64_jim_create(0, 0, 0);
    uint8_t* r = jim64_debug_rdram(); Jim64State s; Jim64SoundEvents ev;
    uint32_t W = r32(r, 0x800AF154), J = r32(r, 0x800AF148);
    for (int f = 0; f < 60; f++) {
        Jim64Inputs in = {0}; if (f >= 10 && f < 40 && (argc < 4 || (f % 4) < 2)) in.buttons = (argc > 4 ? JIM64_BTN_Z : JIM64_BTN_B);
        jim64_jim_tick(0, &in, &s, NULL, &ev);
        uint32_t wr = J + 0x104 + r32(r, J + 0x27C) * 24;
        printf("f%2d act %3u actors %u pool %u ammo %d  wrec %08X %08X %08X  +32A %04X\n", f, s.action, r32(r, W + 0x15C), r16(r, r32(r, W + 0xC0) + 0xC80), (int)r32(r, wr), r32(r, wr + 4), r32(r, wr + 8), r32(r, wr + 12), r16(r, J + 0x32A));
    }
}
