// Headless smoke test: resume Jim, stand him on a flat floor, run / jump / attack, print state.
#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t* slurp(const char* p, size_t* n) {
    FILE* f = fopen(p, "rb"); if (!f) { fprintf(stderr, "cannot open %s\n", p); exit(1); }
    fseek(f, 0, SEEK_END); *n = (size_t)ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b;
}
static float g_floor_y;
static float floor_cb(void* u, float x, float y, float z, float n[3], int* s) {
    n[0] = 0; n[1] = 1; n[2] = 0; *s = 0; return g_floor_y;
}
static int walls_cb(void* u, float p[3], float r, float n[3]) {
    // a wall at x = 400 facing -x
    if (p[0] + r > 400.0f) { p[0] = 400.0f - r; n[0] = -1; n[1] = 0; n[2] = 0; return 1; }
    return 0;
}
static void logf_(const char* m) { printf("  lib: %s\n", m); }

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: jim64_test <ewj3d rom> <jim64-state.bin> [script]\n"); return 2; }
    size_t rn, sn; uint8_t* rom = slurp(argv[1], &rn); uint8_t* st = slurp(argv[2], &sn);
    static uint8_t tex[JIM64_TEXTURE_WIDTH * JIM64_TEXTURE_HEIGHT * 4];
    if (jim64_global_init(rom, rn, st, sn, tex, logf_) != 0) { printf("init failed\n"); return 1; }
    Jim64Collision col = { floor_cb, walls_cb, NULL, NULL };
    jim64_set_collision(&col, NULL);
    g_floor_y = 0;
    int id = jim64_jim_create(0, 0, 0);
    printf("create -> %d\n", id);
    Jim64State s; Jim64Inputs in; memset(&in, 0, sizeof in);
    static float pos[JIM64_GEO_MAX_TRIANGLES * 9], nrm[JIM64_GEO_MAX_TRIANGLES * 9], col_[JIM64_GEO_MAX_TRIANGLES * 9], uv[JIM64_GEO_MAX_TRIANGLES * 6];
    Jim64GeometryBuffers g = { pos, nrm, col_, uv, 0 };
    Jim64SoundEvents snd;
    const char* script = argc > 3 ? argv[3] : "idle:30,run:60,jump:5,air:30,fire:20,whip:20,idle:20";
    char buf[512]; strncpy(buf, script, sizeof buf - 1);
    int frame = 0;
    for (char* tok = strtok(buf, ","); tok; tok = strtok(NULL, ",")) {
        char name[32]; int n = 1; sscanf(tok, "%31[^:]:%d", name, &n);
        for (int i = 0; i < n; i++, frame++) {
            memset(&in, 0, sizeof in);
            if (!strcmp(name, "run")) in.stick_y = 1;
            if (!strcmp(name, "back")) in.stick_y = -1;
            if (!strcmp(name, "right")) in.stick_x = 1;
            if (!strcmp(name, "jump")) in.buttons = JIM64_BTN_A;
            if (!strcmp(name, "air")) { in.buttons = (i < 10) ? JIM64_BTN_A : 0; in.stick_y = 1; }
            if (!strcmp(name, "fire")) in.buttons = JIM64_BTN_B;
            if (!strcmp(name, "whip")) in.buttons = (i % 8 < 4) ? JIM64_BTN_Z : 0;
            jim64_jim_tick(id, &in, &s, &g, &snd);
            if (i % 5 == 0 || i == n - 1)
                printf("%4d %-5s pos %8.2f %8.2f %8.2f  vel %6.2f %6.2f %6.2f  action %3u  hp %d tris %u snd %u\n", frame, name,
                    s.position[0], s.position[1], s.position[2], s.velocity[0], s.velocity[1], s.velocity[2], s.action, s.health, g.num_triangles, snd.count);
        }
    }
    jim64_global_terminate();
    return 0;
}
