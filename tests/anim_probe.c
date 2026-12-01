// Does Jim's mesh animate? Prints how far vertices move (relative to Jim) frame to frame.
#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); if (!f) return 0; fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static float pos[JIM64_GEO_MAX_TRIANGLES * 9], prev[JIM64_GEO_MAX_TRIANGLES * 9], nrm[JIM64_GEO_MAX_TRIANGLES * 9], col[JIM64_GEO_MAX_TRIANGLES * 9], uv[JIM64_GEO_MAX_TRIANGLES * 6];
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    if (jim64_global_init(rom, rn, st, sn, NULL, NULL)) return 1;
    jim64_jim_create(0, 0, 0);
    Jim64GeometryBuffers g = { pos, nrm, col, uv, 0 };
    Jim64State s; int pn = 0;
    for (int f = 0; f <= 120; f++) {
        Jim64Inputs in = { 0 }; in.cam_look_z = 1;
        if (f >= 30 && f < 80) in.stick_y = 1;
        if (f >= 90 && f < 95) in.buttons |= JIM64_BTN_A;
        jim64_jim_tick(0, &in, &s, &g, NULL);
        for (int i = 0; i < g.num_triangles * 3; i++) for (int k = 0; k < 3; k++) pos[i*3+k] -= s.position[k];
        float mx = 0;
        if (pn == g.num_triangles) for (int i = 0; i < pn * 9; i++) { float d = fabsf(pos[i] - prev[i]); if (d > mx) mx = d; }
        printf("f%3d action %2u anim %2u tris %u maxmove %.3f v0 %.2f %.2f %.2f\n", f, s.action, s.anim_id, g.num_triangles, mx, pos[0], pos[1], pos[2]);
        memcpy(prev, pos, sizeof(float) * g.num_triangles * 9); pn = g.num_triangles;
    }
    return 0;
}
