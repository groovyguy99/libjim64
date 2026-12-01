#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static uint32_t r32(uint8_t* r, uint32_t a) { return *(uint32_t*)(r + (a & 0x7FFFFF)); }
static float rf(uint8_t* r, uint32_t a) { return *(float*)(r + (a & 0x7FFFFF)); }
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    jim64_global_init(rom, rn, st, sn, NULL, NULL); jim64_jim_create(0, 0, 0);
    uint8_t* r = jim64_debug_rdram(); Jim64State s; Jim64SoundEvents ev;
    uint32_t W = r32(r, 0x800AF154);
    for (int f = 0; f < 50; f++) {
        Jim64Inputs in = {0}; if (f >= 10 && f < 30) in.buttons = JIM64_BTN_Z;
        jim64_jim_tick(0, &in, &s, NULL, &ev);
        if (f < 26 || f > 34) continue;
        uint32_t P = r32(r, W + 0xC0);
        printf("--- f%d jim %.1f %.1f %.1f\n", f, s.position[0], s.position[1], s.position[2]);
        for (int i = 0; i < 50; i++) {
            uint32_t e = P + 0xC84 + i * 0xA8;
            uint32_t fl = r32(r, e);
            if (!((fl >> 18) & 1)) continue;
            printf("%2d fl %08X |", i, fl);
            for (int k = 0x34; k < 0xA8; k += 4) printf(" %.4g", rf(r, e + k));
            printf("\n");
        }
    }
}
