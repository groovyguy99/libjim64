#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); if (!f) return 0; fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static float P[JIM64_GEO_MAX_TRIANGLES*9],N[JIM64_GEO_MAX_TRIANGLES*9],C[JIM64_GEO_MAX_TRIANGLES*9],U[JIM64_GEO_MAX_TRIANGLES*6];
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    jim64_global_init(rom, rn, st, sn, NULL, NULL);
    jim64_jim_create(atof(argv[3]), atof(argv[4]), atof(argv[5]));
    uint8_t* r = jim64_debug_rdram();
    Jim64GeometryBuffers g = {P,N,C,U,0}; Jim64State s;
    for (int f = 0; f < 60; f++) {
        Jim64Inputs in = {0}; if (f > 20) in.stick_y = 1;
        jim64_jim_tick(0, &in, &s, &g, NULL);
        if (f % 10) continue;
        uint32_t J = *(uint32_t*)(r + 0xAF148);
        int16_t tx = *(int16_t*)(r + (((J + 0x40 + 24) & 0x7FFFFF) ^ 2)), ty = *(int16_t*)(r + (((J + 0x40 + 26) & 0x7FFFFF) ^ 2)), tz = *(int16_t*)(r + (((J + 0x40 + 28) & 0x7FFFFF) ^ 2));
        float mn[3] = {1e9,1e9,1e9}, mx[3] = {-1e9,-1e9,-1e9};
        for (int i = 0; i < g.num_triangles * 3; i++) for (int k = 0; k < 3; k++) { if (P[i*3+k] < mn[k]) mn[k] = P[i*3+k]; if (P[i*3+k] > mx[k]) mx[k] = P[i*3+k]; }
        printf("f%2d pos %8.2f %8.2f %8.2f  mtxT %6d %6d %6d  mesh %7.1f..%7.1f %7.1f..%7.1f %7.1f..%7.1f\n", f, s.position[0], s.position[1], s.position[2], tx, ty, tz, mn[0], mx[0], mn[1], mx[1], mn[2], mx[2]);
    }
}
