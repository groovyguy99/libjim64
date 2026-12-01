#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static uint32_t r32(uint8_t* r, uint32_t a) { return *(uint32_t*)(r + (a & 0x7FFFFF)); }
static uint16_t r16(uint8_t* r, uint32_t a) { return *(uint16_t*)(r + ((a ^ 2) & 0x7FFFFF)); }
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    jim64_global_init(rom, rn, st, sn, NULL, NULL); jim64_jim_create(0, 0, 0);
    uint8_t* r = jim64_debug_rdram(); Jim64State s;
    uint32_t J = r32(r, 0x800AF148);
    for (int f = 0; f < 60; f++) {
        Jim64Inputs in = {0}; in.cam_look_z = 1;
        if (f >= 20 && f < 50) in.stick_y = 1;
        jim64_jim_tick(0, &in, &s, NULL, NULL);
        float t84, t90, dt; memcpy(&t84, r + ((J + 0x84) & 0x7FFFFF), 4); memcpy(&t90, r + ((J + 0x90) & 0x7FFFFF), 4); memcpy(&dt, r + (0x800D2790 & 0x7FFFFF), 4);
        float a2c4, a2cc, a2c0, sc; memcpy(&a2c4, r + ((J + 0x2C4) & 0x7FFFFF), 4); memcpy(&a2cc, r + ((J + 0x2CC) & 0x7FFFFF), 4); memcpy(&a2c0, r + ((J + 0x2C0) & 0x7FFFFF), 4); memcpy(&sc, r + (0x800AF164 & 0x7FFFFF), 4);
        printf("f%02d anim %u frame %u dt %.3f 2C4 %.3f 2CC %.3f 2C0 %.3f AF164 %.3f 2D0 %u\n", f, r16(r, J + 0xC8), r16(r, J + 0xCA), dt, a2c4, a2cc, a2c0, sc, r[(J + 0x2D0) & 0x7FFFFF ^ 3]); (void)t84; (void)t90;
    }
}
