#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static uint32_t snap[8][0x180];
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    jim64_global_init(rom, rn, st, sn, NULL, NULL); jim64_jim_create(0, 0, 0);
    uint32_t* w = (uint32_t*)jim64_debug_rdram(); Jim64State s; int ns = 0; int grp[8];
    for (int f = 0; f < 400; f++) {
        Jim64Inputs in = {0}; in.cam_look_z = -1;
        if (f >= 100 && f < 106) in.buttons = 0x8000;           // jump 1 (standing)
        if (f >= 200 && f < 206) in.buttons = 0x8000;           // jump 2 while running
        if (f >= 180 && f < 300) in.stick_y = 1;
        jim64_jim_tick(0, &in, &s, NULL, NULL);
        int take = (f == 90 || f == 190 || f == 115 || f == 215 || f == 260 || f == 95 || f == 120 || f == 220);
        if (take) { memcpy(snap[ns], &w[0xC6810 / 4], sizeof snap[0]); grp[ns] = (f == 90 || f == 190 || f == 260 || f == 95) ? 0 : 1; printf("f%d y %.2f g%d%c", f, s.position[1], grp[ns], 10); ns++; }
    }
    for (int i = 0; i < 0x180; i++) {
        int ok = 1; uint32_t g0 = 0, g1 = 0; int h0 = 0, h1 = 0;
        for (int k = 0; k < ns; k++) { uint32_t v = snap[k][i]; if (grp[k] == 0) { if (h0 && v != g0) ok = 0; g0 = v; h0 = 1; } else { if (h1 && v != g1) ok = 0; g1 = v; h1 = 1; } }
        if (ok && g0 != g1) printf("+%03X ground %08X air %08X%c", i * 4, g0, g1, 10);
    }
}
