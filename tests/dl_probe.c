#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static float P[JIM64_GEO_MAX_TRIANGLES*9],N[JIM64_GEO_MAX_TRIANGLES*9],C[JIM64_GEO_MAX_TRIANGLES*9],U[JIM64_GEO_MAX_TRIANGLES*6];
static uint32_t r32(uint8_t* r, uint32_t a) { return *(uint32_t*)(r + (a & 0x7FFFFF)); }
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    jim64_global_init(rom, rn, st, sn, NULL, NULL); jim64_jim_create(0, 0, 0);
    uint8_t* r = jim64_debug_rdram(); Jim64GeometryBuffers g = {P,N,C,U,0}; Jim64State s;
    int stop = atoi(argv[3]);
    for (int f = 0; f <= stop; f++) {
        Jim64Inputs in = {0};
        if (f >= 30 && f < 125) { in.stick_y = 1; in.stick_x = -0.3f; }
        if (f >= 90 && f < 100) in.buttons |= JIM64_BTN_A;
        if (f >= 145) in.buttons |= JIM64_BTN_Z;
        jim64_jim_tick(0, &in, &s, &g, NULL);
    }
    for (uint32_t a = 0x80410000; ; a += 8) {
        uint32_t hi = r32(r, a), lo = r32(r, a + 4);
        printf("%08X: %08X %08X\n", a, hi, lo);
        if ((hi >> 24) == 0xB8) break;
        if ((hi >> 24) == 0x01) { // print matrix translation
            uint32_t m = lo; int16_t t[3]; for (int k = 0; k < 3; k++) t[k] = (int16_t)(*(uint16_t*)(r + (((m + 24 + 2*k) & 0x7FFFFF) ^ 2)));
            printf("    T %d %d %d\n", t[0], t[1], t[2]);
        }
    }
    FILE* o = fopen("tests/dl_out.bin", "wb");
    for (uint32_t i = 0; i < 0x800000; i += 4) { uint32_t w = *(uint32_t*)(r + i); uint8_t b[4] = { w >> 24, w >> 16, w >> 8, w }; fwrite(b, 1, 4, o); }
    fclose(o);
}
