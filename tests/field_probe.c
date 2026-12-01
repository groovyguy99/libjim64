#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static float rf(uint8_t* r, uint32_t a) { float f; memcpy(&f, r + (a & 0x7FFFFF), 4); return f; }
static uint32_t r32(uint8_t* r, uint32_t a) { return *(uint32_t*)(r + (a & 0x7FFFFF)); }
// stick script: f<20 idle, 20-50 forward, 50-80 right, 80-110 back. dump floats every 10 frames
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    jim64_global_init(rom, rn, st, sn, NULL, NULL); if (argc > 7) jim64_jim_create((float)atof(argv[5]), (float)atof(argv[6]), (float)atof(argv[7])); else jim64_jim_create(0, 0, 0);
    uint8_t* r = jim64_debug_rdram(); Jim64State s;
    uint32_t J = r32(r, 0x800AF148);
    static float snap[12][0x200];
    int ns = 0;
    for (int f = 0; f < 120; f++) {
        Jim64Inputs in = {0}; if (getenv("CAM")) { in.cam_look_x = 0; in.cam_look_z = -1; }
        if (argc > 3) { in.stick_x = (float)atof(argv[3]); in.stick_y = (float)atof(argv[4]); } else if (f >= 20 && f < 50) in.stick_y = 1; else if (f >= 50 && f < 80) in.stick_x = 1; else if (f >= 80 && f < 110) in.stick_y = -1;
        jim64_jim_tick(0, &in, &s, NULL, NULL);
        if (f % 8 == 0) printf("  f%d %.3f %.3f vx %.3f vz %.3f%c", f, s.position[0], s.position[2], rf(r, J+0x2D4), rf(r, J+0x2DC), 10); if (f % 8 == 0) printf("   320=%u 324=%.3f 2F4=%08X 290=%08X%c", r32(r,J+0x320), rf(r,J+0x324), r32(r,J+0x2F4), r32(r,J+0x290), 10);
        if (f % 10 == 9) { for (int i = 0; i < 0x200; i++) snap[ns][i] = rf(r, J + i * 4); printf("f%d pos %.2f %.2f %.2f act %u\n", f, s.position[0], s.position[1], s.position[2], s.action); ns++; }
    }
    for (int i = 0; i < 0x200; i++) {
        int ch = 0, ok = 1;
        for (int k = 0; k < ns; k++) { float v = snap[k][i]; if (!isfinite(v) || fabsf(v) > 1e5f || (v != 0 && fabsf(v) < 1e-6f)) ok = 0; if (k && v != snap[k-1][i]) ch = 1; }
        if (!ch || !ok) continue;
        printf("+%03X:", i * 4); for (int k = 0; k < ns; k++) printf(" %8.3f", snap[k][i]); printf("\n");
    }
}
