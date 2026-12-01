// Record an animation clip of Jim for the character wheel's preview cards (same format as librayman64 tests/clip_dump.c):
// clip_dump <rom> <state> <out.clip> <warm ticks> <record ticks> <stick_y>
#include "libjim64.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); if (!f) { printf("cannot open %s\n", p); exit(1); } fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static float pos[JIM64_GEO_MAX_TRIANGLES * 9], nrm[JIM64_GEO_MAX_TRIANGLES * 9], col[JIM64_GEO_MAX_TRIANGLES * 9], uv[JIM64_GEO_MAX_TRIANGLES * 6], tst[JIM64_GEO_MAX_TRIANGLES * 6];
static int16_t ti[JIM64_GEO_MAX_TRIANGLES];
static uint8_t atlas[JIM64_TEXTURE_WIDTH * JIM64_TEXTURE_HEIGHT * 4];
int main(int argc, char** argv) {
    if (argc < 7) { printf("usage: clip_dump rom state out warm record stick_y\n"); return 1; }
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    if (jim64_global_init(rom, rn, st, sn, atlas, NULL)) return 1;
    jim64_jim_create(0, 0, 0);
    Jim64GeometryBuffers g = { pos, nrm, col, uv, ti, tst, 0 };
    Jim64State s; Jim64Inputs in = { 0 };
    int warm = atoi(argv[4]), rec = atoi(argv[5]); float sy = (float)atof(argv[6]);
    in.cam_look_z = 1;
    for (int i = 0; i < warm; i++) { in.stick_y = sy; jim64_jim_tick(0, &in, &s, &g, NULL); }
    FILE* f = fopen(argv[3], "wb");
    fwrite("CLIP", 1, 4, f);
    uint32_t nt = (uint32_t)jim64_texture_count(); fwrite(&nt, 4, 1, f);
    int gen; const uint8_t* at = jim64_texture_atlas(&gen);
    for (uint32_t t = 0; t < nt; t++) {
        Jim64TextureInfo q; jim64_texture_info((int)t, &q);
        uint16_t w = q.width, h = q.height; uint8_t ws = q.wrap_s, wt = q.wrap_t;
        fwrite(&w, 2, 1, f); fwrite(&h, 2, 1, f); fwrite(&ws, 1, 1, f); fwrite(&wt, 1, 1, f);
        for (int y = 0; y < h; y++) fwrite(at + ((size_t)(q.atlas_y + y) * JIM64_TEXTURE_WIDTH + q.atlas_x) * 4, 4, w, f);
    }
    uint32_t nf = (uint32_t)rec; fwrite(&nf, 4, 1, f);
    for (int i = 0; i < rec; i++) {
        in.stick_y = sy;
        jim64_jim_tick(0, &in, &s, &g, NULL);
        const float a = s.facing_angle, ca = cosf(a), sa = sinf(a);
        uint32_t n = g.num_triangles; fwrite(&n, 4, 1, f);
        for (uint32_t t = 0; t < n; t++) {
            int16_t tx = ti[t]; fwrite(&tx, 2, 1, f);
            for (int k = 0; k < 3; k++) {
                const float* p = pos + (t * 3 + k) * 3;
                float x = p[0] - s.position[0], y = p[1] - s.position[1], z = p[2] - s.position[2];
                float o[8] = { x * ca - z * sa, y, x * sa + z * ca, col[(t*3+k)*3], col[(t*3+k)*3+1], col[(t*3+k)*3+2], tst[(t*3+k)*2], tst[(t*3+k)*2+1] };
                fwrite(o, 4, 8, f);
            }
        }
    }
    fclose(f);
    printf("wrote %d frames, %u textures, last %d tris, pos %.2f %.2f %.2f yaw %.2f\n", rec, nt, g.num_triangles, s.position[0], s.position[1], s.position[2], s.facing_angle);
    return 0;
}
