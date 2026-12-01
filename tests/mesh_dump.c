// Ticks Jim through a short input script and writes his mesh (OBJ-like text) + texture atlas.
#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); if (!f) return 0; fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static float pos[JIM64_GEO_MAX_TRIANGLES * 9], nrm[JIM64_GEO_MAX_TRIANGLES * 9], col[JIM64_GEO_MAX_TRIANGLES * 9], uv[JIM64_GEO_MAX_TRIANGLES * 6];
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    if (jim64_global_init(rom, rn, st, sn, NULL, NULL)) return 1;
    jim64_jim_create(0, 0, 0);
    Jim64GeometryBuffers g = { pos, nrm, col, uv, 0 };
    Jim64State s;
    // frames to dump: 2 idle, 40 running, 95 jump, 150 whip
    int dumps[] = { 2, 40, 150, 158 }, di = 0;
    for (int f = 0; f <= 158; f++) {
        Jim64Inputs in = { 0 };
        if (f >= 30 && f < 125) { in.stick_y = 1; in.stick_x = -0.3f; }
        if (f >= 90 && f < 100) in.buttons |= JIM64_BTN_A;
        if (f >= 145) in.buttons |= (argc > 4 ? JIM64_BTN_B : JIM64_BTN_Z);
        jim64_jim_tick(0, &in, &s, &g, NULL);
        if (di < 4 && f == dumps[di]) {
            char name[256]; sprintf(name, "%s_%d.mesh", argv[3], f);
            FILE* o = fopen(name, "w");
            fprintf(o, "# pos %.2f %.2f %.2f action %u\n", s.position[0], s.position[1], s.position[2], s.action);
            for (int i = 0; i < g.num_triangles * 3; i++)
                fprintf(o, "%f %f %f %f %f %f %f %f\n", pos[i*3], pos[i*3+1], pos[i*3+2], uv[i*2], uv[i*2+1], col[i*3], col[i*3+1], col[i*3+2]);
            fclose(o);
            printf("frame %d: %d triangles\n", f, g.num_triangles);
            di++;
        }
    }
    int gen; const uint8_t* at = jim64_texture_atlas(&gen);
    char name[256]; sprintf(name, "%s_atlas.rgba", argv[3]);
    FILE* o = fopen(name, "wb"); fwrite(at, 1, JIM64_TEXTURE_WIDTH * JIM64_TEXTURE_HEIGHT * 4, o); fclose(o);
    printf("atlas generation %d\n", gen);
    return 0;
}
