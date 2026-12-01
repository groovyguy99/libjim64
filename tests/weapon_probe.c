#include "libjim64.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t* rd(const char* p, size_t* n) { FILE* f = fopen(p, "rb"); fseek(f, 0, 2); *n = ftell(f); fseek(f, 0, 0); uint8_t* b = malloc(*n); fread(b, 1, *n, f); fclose(f); return b; }
static uint32_t r32(uint8_t* r, uint32_t a) { return *(uint32_t*)(r + (a & 0x7FFFFF)); }
static float P[JIM64_GEO_MAX_TRIANGLES*9],N[JIM64_GEO_MAX_TRIANGLES*9],C[JIM64_GEO_MAX_TRIANGLES*9],U[JIM64_GEO_MAX_TRIANGLES*6];
int main(int argc, char** argv) {
    size_t rn, sn; uint8_t* rom = rd(argv[1], &rn); uint8_t* st = rd(argv[2], &sn);
    jim64_global_init(rom, rn, st, sn, NULL, NULL); jim64_jim_create(0, 0, 0);
    uint8_t* r = jim64_debug_rdram(); uint32_t J = r32(r, 0x800AF148);
    printf("weapon %u\n", r32(r, J + 0x27C));
    for (int i = 0; i < 12; i++) { printf("rec %2d:", i); for (int k = 0; k < 6; k++) printf(" %08X", r32(r, J + 0x104 + i * 24 + k * 4)); printf("\n"); }
    if (getenv("SEL")) r[(0x800E022D & 0x7FFFFF) ^ 3] = 1;
    if (getenv("GIVE")) for (int i = 1; i < 12; i++) { uint32_t a = (J + 0x104 + i * 24) & 0x7FFFFF; *(uint32_t*)(r + a) = 50; }
    Jim64GeometryBuffers g = {P,N,C,U,0}; Jim64State s; Jim64SoundEvents snd;
    unsigned script = argc > 3 ? strtoul(argv[3], 0, 16) : 0x10;
    int last_w = -1, last_a = -1, last_anim = -1;
    for (int f = 0; f < 400; f++) {
        Jim64Inputs in = {0}; in.cam_look_z = 1;
        int ph = f % 40;
        if (f > 10 && ph < 3) in.buttons = (uint16_t)script;
        if (ph >= 15 && ph < 25) in.buttons |= JIM64_BTN_Z;
        jim64_jim_tick(0, &in, &s, &g, &snd);
        if ((int)s.weapon != last_w || (int)s.anim_id != last_anim) {
            printf("f%3d weapon %d ammo %d anim %d action %u tris %d snd", f, s.weapon, s.ammo, s.anim_id, s.action, g.num_triangles);
            for (int k = 0; k < snd.count; k++) printf(" %d", snd.ids[k]); printf("\n");
            last_w = s.weapon; last_anim = s.anim_id;
        }
        (void)last_a;
    }
}
